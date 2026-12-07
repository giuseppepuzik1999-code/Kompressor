#include "Visualisers.h"

//==============================================================================
// WaveformScope
//==============================================================================
WaveformScope::WaveformScope()
    : history ((size_t) VisualKompressorProcessor::scopeColumns)   // Speicher einmalig reservieren
{
    setOpaque (true);
}

void WaveformScope::addFrame (const ScopeFrame& frame)
{
    history[(size_t) writeIndex] = frame;
    writeIndex = (writeIndex + 1) % (int) history.size();
}

void WaveformScope::setThresholdDb (float newThresholdDb)
{
    thresholdDb = newThresholdDb;
}

void WaveformScope::paint (juce::Graphics& g)
{
    g.fillAll (Colours::panel);

    auto area = getLocalBounds().toFloat().reduced (1.0f);

    // Oben ein eigener Streifen fuer die Gain Reduction, darunter die Wellenform
    auto grLane = area.removeFromTop (std::round (area.getHeight() * 0.27f));
    g.setColour (Colours::background.withAlpha (0.6f));
    g.fillRect (grLane);
    g.setColour (Colours::grid.brighter (0.2f));
    g.drawHorizontalLine ((int) grLane.getBottom(), grLane.getX(), grLane.getRight());

    const float centreY = area.getCentreY();
    const float halfH   = area.getHeight() * 0.5f;
    const int   numCols = (int) history.size();
    const float colW    = area.getWidth() / (float) numCols;

    // Pegel (linear) -> Ausschlag in Pixeln, ueber eine dB-Skala
    auto amplitudeToPixels = [&] (float linear)
    {
        const float db = juce::Decibels::gainToDecibels (linear, minDb);
        return halfH * juce::jlimit (0.0f, 1.0f, (db - minDb) / -minDb);
    };

    // --- Hilfslinien alle 12 dB --------------------------------------------
    g.setColour (Colours::grid);
    for (float db = -48.0f; db < 0.0f; db += 12.0f)
    {
        const float h = halfH * (db - minDb) / -minDb;
        g.drawHorizontalLine ((int) (centreY - h), area.getX(), area.getRight());
        g.drawHorizontalLine ((int) (centreY + h), area.getX(), area.getRight());
    }
    g.setColour (Colours::grid.brighter (0.3f));
    g.drawHorizontalLine ((int) centreY, area.getX(), area.getRight());

    // --- Attack/Release-Phasen bestimmen --------------------------------------
    // Pro Spalte: 1 = Attack (Absenkung waechst), 2 = Release (Absenkung sinkt), 0 = ruhig
    auto phaseOf = [] (const ScopeFrame& f)
    {
        constexpr float minChangeDb = 0.02f;   // kleinere Aenderungen = "haelt gerade"
        if (f.grChangeDb >  minChangeDb) return 1;
        if (f.grChangeDb < -minChangeDb) return 2;
        return 0;
    };
    auto phaseColour = [] (int phase) { return phase == 1 ? Colours::attack : Colours::release; };

    // Zusammenhaengende Spalten mit gleicher Phase als ein Rechteck zeichnen
    auto forEachPhaseRun = [&] (auto&& draw)
    {
        int runStart = 0, runPhase = phaseOf (history[(size_t) writeIndex]);
        for (int i = 1; i <= numCols; ++i)
        {
            const int phase = i < numCols ? phaseOf (history[(size_t) ((writeIndex + i) % numCols)]) : -1;
            if (phase != runPhase)
            {
                if (runPhase > 0)
                    draw (runPhase, area.getX() + (float) runStart * colW, area.getX() + (float) i * colW);
                runStart = i;
                runPhase = phase;
            }
        }
    };

    // --- Wellenformen als gefuellte Flaechen (gespiegelt um die Mitte) ------
    auto buildPath = [&] (bool useOutput)
    {
        juce::Path p;
        p.startNewSubPath (area.getX(), centreY);
        for (int i = 0; i < numCols; ++i)   // oben, alt -> neu
        {
            const auto& f = history[(size_t) ((writeIndex + i) % numCols)];
            p.lineTo (area.getX() + (float) i * colW, centreY - amplitudeToPixels (useOutput ? f.outputPeak : f.inputPeak));
        }
        for (int i = numCols - 1; i >= 0; --i)   // unten, neu -> alt
        {
            const auto& f = history[(size_t) ((writeIndex + i) % numCols)];
            p.lineTo (area.getX() + (float) i * colW, centreY + amplitudeToPixels (useOutput ? f.outputPeak : f.inputPeak));
        }
        p.closeSubPath();
        return p;
    };

    g.setColour (Colours::input.withAlpha (0.55f));
    g.fillPath (buildPath (false));
    g.setColour (Colours::accent.withAlpha (0.85f));
    g.fillPath (buildPath (true));

    // --- Threshold-Linie ----------------------------------------------------
    {
        const float h = halfH * juce::jlimit (0.0f, 1.0f, (thresholdDb - minDb) / -minDb);
        const float dashes[] = { 6.0f, 4.0f };
        g.setColour (Colours::threshold.withAlpha (0.8f));
        g.drawDashedLine ({ area.getX(), centreY - h, area.getRight(), centreY - h }, dashes, 2, 1.2f);
        g.drawDashedLine ({ area.getX(), centreY + h, area.getRight(), centreY + h }, dashes, 2, 1.2f);
        g.setFont (12.0f);
        g.drawText ("Threshold " + juce::String (thresholdDb, 1) + " dB",
                    juce::Rectangle<float> (area.getX() + 6.0f, centreY - h - 16.0f, 160.0f, 14.0f),
                    juce::Justification::centredLeft);
    }

    // --- Gain Reduction von oben als rote Flaeche ---------------------------
    {
        juce::Path grFill, grLine;
        grFill.startNewSubPath (grLane.getX(), grLane.getY());
        for (int i = 0; i < numCols; ++i)
        {
            const auto& f = history[(size_t) ((writeIndex + i) % numCols)];
            const float y = grLane.getY() + grLane.getHeight() * juce::jlimit (0.0f, 1.0f, f.gainReductionDb / maxGrDb);
            const float x = area.getX() + (float) i * colW;
            grFill.lineTo (x, y);
            if (i == 0) grLine.startNewSubPath (x, y); else grLine.lineTo (x, y);
        }
        grFill.lineTo (grLane.getRight(), grLane.getY());
        grFill.closeSubPath();

        g.setColour (Colours::reduction.withAlpha (0.35f));
        g.fillPath (grFill);

        // Attack-/Release-Abschnitte der GR-Flaeche einfaerben (blau / gruen, als Verlauf)
        g.saveState();
        g.reduceClipRegion (grFill);
        forEachPhaseRun ([&] (int phase, float x1, float x2)
        {
            // Farbverlauf: Attack wird zum Ende hin kraeftiger (dort packt er am staerksten zu),
            // Release ist am Anfang am kraeftigsten und blendet dann aus.
            const auto strong = phaseColour (phase);
            const auto faint  = phaseColour (phase).withAlpha (0.12f);
            const bool isAttack = phase == 1;
            g.setGradientFill (juce::ColourGradient (isAttack ? faint : strong, x1, 0.0f,
                                                     isAttack ? strong : faint, x2, 0.0f, false));
            g.fillRect (juce::Rectangle<float>::leftTopRightBottom (x1, grLane.getY(), x2, grLane.getBottom()));
        });
        g.restoreState();

        g.setColour (Colours::reduction);
        g.strokePath (grLine, juce::PathStrokeType (1.5f));

        // Am Ende jedes Attacks (= Uebergang Blau -> Gruen) ist die Absenkung am groessten:
        // dort eine senkrechte Linie, damit man den hoechsten GR-Punkt direkt sieht.
        forEachPhaseRun ([&] (int phase, float, float x2)
        {
            if (phase != 1 || x2 >= area.getRight() - 0.5f)   // nur Attacks, die schon zu Ende sind
                return;

            // GR-Wert an dieser Stelle: oben kraeftig bis zur Kurve, darunter blass bis zur Skala
            const int col = juce::jlimit (0, numCols - 1, juce::roundToInt ((x2 - area.getX()) / colW) - 1);
            const auto& f = history[(size_t) ((writeIndex + col) % numCols)];
            const float yPeak = grLane.getY() + grLane.getHeight() * juce::jlimit (0.0f, 1.0f, f.gainReductionDb / maxGrDb);

            g.setColour (Colours::text);
            g.drawLine (x2, grLane.getY(), x2, yPeak, 2.0f);
            g.setColour (Colours::text.withAlpha (0.25f));
            g.drawLine (x2, yPeak, x2, grLane.getBottom(), 1.0f);
        });

        // GR-Skala rechts (0 dB oben, 24 dB unten)
        g.setFont (11.0f);
        for (float db = 6.0f; db <= 18.0f; db += 6.0f)
        {
            const float y = grLane.getY() + grLane.getHeight() * db / maxGrDb;
            g.setColour (Colours::grid);
            g.drawHorizontalLine ((int) y, grLane.getX(), grLane.getRight() - 36.0f);
            g.setColour (Colours::reduction.withAlpha (0.7f));
            g.drawText ("-" + juce::String ((int) db), juce::Rectangle<float> (grLane.getRight() - 34.0f, y - 7.0f, 30.0f, 14.0f),
                        juce::Justification::centredRight);
        }
        g.setColour (Colours::dimText);
        g.drawText ("Gain Reduction", grLane.withTrimmedLeft (8.0f).removeFromTop (16.0f),
                    juce::Justification::centredLeft);
    }

    // --- Legende ------------------------------------------------------------
    auto legend = juce::Rectangle<float> (area.getX() + 8.0f, area.getBottom() - 20.0f, 460.0f, 14.0f);
    auto drawKey = [&] (juce::Colour c, const juce::String& name)
    {
        g.setColour (c);
        g.fillRect (legend.removeFromLeft (10.0f).reduced (0.0f, 2.0f));
        legend.removeFromLeft (4.0f);
        g.setColour (Colours::dimText);
        g.drawText (name, legend.removeFromLeft (70.0f), juce::Justification::centredLeft);
    };
    g.setFont (12.0f);
    drawKey (Colours::input,     "Eingang");
    drawKey (Colours::accent,    "Ausgang");
    drawKey (Colours::reduction, "Reduktion");
    drawKey (Colours::attack,    "Attack");
    drawKey (Colours::release,   "Release");

    g.setColour (Colours::grid.brighter (0.2f));
    g.drawRect (getLocalBounds(), 1);
}

//==============================================================================
// TransferCurve
//==============================================================================
void TransferCurve::setParameters (float newThreshold, float newRatio, float newKnee, float newMakeup)
{
    thresholdDb = newThreshold;
    ratio       = newRatio;
    kneeDb      = newKnee;
    makeupDb    = newMakeup;
}

void TransferCurve::setLevel (float newInputDb, float newGainReductionDb)
{
    inputDb         = newInputDb;
    gainReductionDb = newGainReductionDb;

    trail[trailIndex] = { inputDb, inputDb - gainReductionDb + makeupDb };
    trailIndex = (trailIndex + 1) % trailLength;
}

juce::Point<float> TransferCurve::dbToPoint (juce::Rectangle<float> area, float inDb, float outDb) const
{
    const float range = maxDb - minDb;
    return { area.getX()      + area.getWidth()  * (inDb  - minDb) / range,
             area.getBottom() - area.getHeight() * (outDb - minDb) / range };
}

void TransferCurve::paint (juce::Graphics& g)
{
    g.fillAll (Colours::panel);

    const auto area = getLocalBounds().toFloat().reduced (24.0f, 18.0f).withTrimmedTop (4.0f);

    // --- Raster + Beschriftung ----------------------------------------------
    g.setFont (11.0f);
    for (float db = -48.0f; db <= 0.0f; db += 12.0f)
    {
        const auto p = dbToPoint (area, db, db);
        g.setColour (Colours::grid);
        g.drawVerticalLine   ((int) p.x, area.getY(), area.getBottom());
        g.drawHorizontalLine ((int) p.y, area.getX(), area.getRight());
        g.setColour (Colours::dimText.withAlpha (0.7f));
        g.drawText (juce::String ((int) db), juce::Rectangle<float> (p.x - 15.0f, area.getBottom() + 2.0f, 30.0f, 12.0f),
                    juce::Justification::centred);
        g.drawText (juce::String ((int) db), juce::Rectangle<float> (area.getX() - 24.0f, p.y - 6.0f, 21.0f, 12.0f),
                    juce::Justification::centredRight);
    }

    g.saveState();
    g.reduceClipRegion (area.toNearestInt());

    // --- 1:1-Linie (ohne Kompression) ---------------------------------------
    const float dashes[] = { 4.0f, 4.0f };
    g.setColour (Colours::dimText.withAlpha (0.5f));
    g.drawDashedLine ({ dbToPoint (area, minDb, minDb), dbToPoint (area, maxDb, maxDb) }, dashes, 2, 1.0f);

    // --- Knie-Bereich leicht hinterlegen + Threshold-Linie -------------------
    if (kneeDb > 0.0f)
    {
        const float x1 = dbToPoint (area, thresholdDb - kneeDb * 0.5f, 0.0f).x;
        const float x2 = dbToPoint (area, thresholdDb + kneeDb * 0.5f, 0.0f).x;
        g.setColour (Colours::threshold.withAlpha (0.07f));
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (x1, area.getY(), x2, area.getBottom()));
    }
    const float thrX = dbToPoint (area, thresholdDb, 0.0f).x;
    g.setColour (Colours::threshold.withAlpha (0.7f));
    g.drawDashedLine ({ thrX, area.getY(), thrX, area.getBottom() }, dashes, 2, 1.0f);

    // --- Die Kennlinie selbst (mit derselben Formel wie im Audio-Teil) -------
    juce::Path curve;
    const int steps = 200;
    for (int i = 0; i <= steps; ++i)
    {
        const float in  = minDb + (maxDb - minDb) * (float) i / (float) steps;
        const float out = in - VisualKompressorProcessor::computeGainReductionDb (in, thresholdDb, ratio, kneeDb) + makeupDb;
        const auto p = dbToPoint (area, in, out);
        if (i == 0) curve.startNewSubPath (p); else curve.lineTo (p);
    }
    g.setColour (Colours::accent);
    g.strokePath (curve, juce::PathStrokeType (2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // --- Spur, rote GR-Linie und Punkt ---------------------------------------
    for (int i = 0; i < trailLength; ++i)
    {
        const auto& t = trail[(trailIndex + i) % trailLength];   // alt -> neu
        if (t.x <= minDb) continue;
        const float age = (float) (i + 1) / (float) trailLength;
        g.setColour (Colours::text.withAlpha (0.25f * age));
        g.fillEllipse (juce::Rectangle<float> (5.0f, 5.0f).withCentre (dbToPoint (area, t.x, t.y)));
    }

    if (inputDb > minDb)
    {
        const auto uncompressed = dbToPoint (area, inputDb, inputDb + makeupDb);
        const auto now          = dbToPoint (area, inputDb, inputDb - gainReductionDb + makeupDb);

        if (gainReductionDb > 0.05f)
        {
            g.setColour (Colours::reduction);
            g.drawLine ({ uncompressed, now }, 3.0f);
        }

        g.setColour (Colours::text);
        g.fillEllipse (juce::Rectangle<float> (12.0f, 12.0f).withCentre (now));
        g.setColour (Colours::accent);
        g.drawEllipse (juce::Rectangle<float> (12.0f, 12.0f).withCentre (now), 2.0f);
    }

    g.restoreState();

    // --- Werte als Text ------------------------------------------------------
    g.setFont (12.0f);
    g.setColour (Colours::dimText);
    g.drawText ("Ratio " + juce::String (ratio, 1) + ":1   Knee " + juce::String (kneeDb, 1) + " dB",
                getLocalBounds().removeFromTop (18).reduced (8, 0).toFloat(), juce::Justification::centredLeft);
    g.setColour (Colours::reduction);
    g.drawText ("GR -" + juce::String (gainReductionDb, 1) + " dB",
                getLocalBounds().removeFromTop (18).reduced (8, 0).toFloat(), juce::Justification::centredRight);

    g.setColour (Colours::grid.brighter (0.2f));
    g.drawRect (getLocalBounds(), 1);
}

//==============================================================================
// GainReductionMeter
//==============================================================================
void GainReductionMeter::setValueDb (float newDb)
{
    valueDb = newDb;
    repaint();
}

void GainReductionMeter::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    auto labelArea = area.removeFromTop (20.0f);
    auto textArea  = area.removeFromBottom (20.0f);

    g.setColour (Colours::dimText);
    g.setFont (14.0f);
    g.drawText ("GR", labelArea, juce::Justification::centred);

    auto bar = area.reduced (12.0f, 4.0f);
    g.setColour (Colours::panel);
    g.fillRect (bar);

    // Gain Reduction waechst von oben nach unten
    const float proportion = juce::jlimit (0.0f, 1.0f, valueDb / maxDb);
    g.setColour (Colours::reduction);
    g.fillRect (bar.withHeight (bar.getHeight() * proportion));

    // Skala alle 6 dB
    g.setColour (Colours::dimText.withAlpha (0.4f));
    for (float db = 6.0f; db < maxDb; db += 6.0f)
    {
        const float y = bar.getY() + bar.getHeight() * (db / maxDb);
        g.drawHorizontalLine ((int) y, bar.getX(), bar.getRight());
    }

    g.setColour (Colours::text);
    g.drawText ("-" + juce::String (valueDb, 1), textArea, juce::Justification::centred);
}
