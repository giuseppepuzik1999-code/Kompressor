#include "Visualisers.h"

//==============================================================================
// Beschriftung mit dunklem Kasten dahinter, damit sie ueber Wellenform und
// farbigen Flaechen immer lesbar bleibt.
static void drawBoxedText (juce::Graphics& g, const juce::String& text, juce::Point<float> topLeft,
                           juce::Colour colour, float fontSize = 12.0f)
{
    const juce::Font font { juce::FontOptions (fontSize) };
    const float w = juce::GlyphArrangement::getStringWidth (font, text) + 8.0f;
    const auto box = juce::Rectangle<float> (topLeft.x, topLeft.y, w, fontSize + 4.0f);
    g.setColour (Colours::background.withAlpha (0.75f));
    g.fillRect (box);
    g.setColour (colour);
    g.setFont (font);
    g.drawText (text, box, juce::Justification::centred);
}

//==============================================================================
// WaveformScope
//==============================================================================
WaveformScope::WaveformScope (juce::AudioProcessorValueTreeState& state)
    : history ((size_t) VisualKompressorProcessor::scopeColumns),  // Speicher einmalig reservieren
      phases  ((size_t) VisualKompressorProcessor::scopeColumns),
      apvts (state)
{
    setOpaque (true);
}

// Namen der Eigenschaften im gespeicherten Zustand (Projekt-Datei)
static const juce::Identifier layerIds[] = { "showAttack", "showRelease", "showProtect", "showPeak", "showHit" };

bool WaveformScope::isLayerVisible (Layer layer) const
{
    return (bool) apvts.state.getProperty (layerIds[layer], true);   // Standard: an
}

void WaveformScope::toggleLayer (Layer layer)
{
    apvts.state.setProperty (layerIds[layer], ! isLayerVisible (layer), nullptr);
    repaint();
}

int WaveformScope::legendLayerAt (juce::Point<float> p) const
{
    for (int i = 0; i < numLayers; ++i)
        if (legendHitAreas[(size_t) i].contains (p))
            return i;
    return -1;
}

void WaveformScope::mouseDown (const juce::MouseEvent& e)
{
    const int layer = legendLayerAt (e.position);
    if (layer >= 0)
        toggleLayer ((Layer) layer);
}

void WaveformScope::mouseMove (const juce::MouseEvent& e)
{
    setMouseCursor (legendLayerAt (e.position) >= 0 ? juce::MouseCursor::PointingHandCursor
                                                    : juce::MouseCursor::NormalCursor);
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
    // Pro Spalte: 1 = Attack (Absenkung waechst), 2 = Release (Absenkung sinkt), 0 = keine/haelt.
    // Der Audio-Teil meldet die Wendepunkte der GR-Kurve (grTurn, mit Hysterese, siehe
    // processBlock): +1 = sie steigt wieder (ein Attack hat am Tal davor begonnen; ausserhalb
    // von Protect ist das auch der Schlag = gelbe Linie), -1 = der Attack ist vorbei (Gipfel
    // oder Plateau davor). Vom Tal bis zum Gipfel = Attack, vom Gipfel bis zum Tal = Release.
    // So passen Farben und gelbe Linie immer zusammen, egal wie lang Attack und Release sind.
    {
        constexpr float silentGrDb = 0.05f;   // darunter: keine Kompression mehr
        auto grAt = [&] (int i) { return history[(size_t) ((writeIndex + i) % numCols)].gainReductionDb; };
        auto tolAt = [] (float db) { return 0.3f * VisualKompressorProcessor::turnHysteresisDb (db); };

        auto extremeIn = [&] (int from, int to, bool wantMax)
        {
            int best = from;
            for (int k = from; k <= to; ++k)
                if (wantMax ? grAt (k) > grAt (best) : grAt (k) < grAt (best))
                    best = k;
            return best;
        };

        // Von "from" (Tal/Gipfel) bis "to" (Gipfel/Tal) faerben, aber nur dort, wo die Kurve
        // sich wirklich bewegt: flache Stuecke am Anfang und Ende bleiben ohne Farbe.
        auto fillSegment = [&] (int from, int to, int phase)
        {
            if (to <= from)
                return;
            const bool rising = phase == 1;
            const float startDb = grAt (from), endDb = grAt (to);
            int end = to;
            for (int k = from; k <= to; ++k)
                if (rising ? grAt (k) >= endDb - tolAt (endDb) : grAt (k) <= endDb + tolAt (endDb)) { end = k; break; }
            int start = from;
            for (int k = from; k <= end; ++k)
                if (rising ? grAt (k) <= startDb + tolAt (startDb) : grAt (k) >= startDb - tolAt (startDb)) start = k;
            for (int k = start; k <= end; ++k)
                phases[(size_t) k] = phase;
        };

        std::fill (phases.begin(), phases.end(), 0);
        int segStart = 0, lastTurn = 0, lastTurnIdx = 0;
        for (int i = 0; i < numCols; ++i)
        {
            const int turn = history[(size_t) ((writeIndex + i) % numCols)].grTurn;
            if (turn == 0)
                continue;
            if (turn > 0)
            {   // Fuss des Anstiegs: von hier aus zurueck, solange es weiter bergab geht.
                // Bis dahin Release (bzw. Halten), ab da Attack.
                int valley = i;
                while (valley > lastTurnIdx && grAt (valley - 1) < grAt (valley))
                    --valley;
                if (lastTurn <= 0)
                    fillSegment (segStart, valley, 2);
                segStart = valley;
            }
            else
            {   // Gipfel zwischen letztem Wendepunkt und hier: bis dahin Attack
                const int peak = extremeIn (lastTurnIdx, i, true);
                if (lastTurn >= 0)
                    fillSegment (segStart, peak, 1);
                segStart = peak;
            }
            lastTurn = turn;
            lastTurnIdx = i;
        }
        // Letzter, noch laufender Abschnitt
        if (lastTurn > 0)       fillSegment (segStart, extremeIn (lastTurnIdx, numCols - 1, true), 1);
        else if (lastTurn < 0)  fillSegment (segStart, extremeIn (lastTurnIdx, numCols - 1, false), 2);

        // Ohne Absenkung keine Farbe
        for (int i = 0; i < numCols; ++i)
            if (grAt (i) < silentGrDb)
                phases[(size_t) i] = 0;
    }
    auto phaseColour = [] (int phase) { return phase == 1 ? Colours::attack : Colours::release; };

    // Zusammenhaengende Spalten mit gleicher Phase als ein Rechteck zeichnen
    auto forEachPhaseRun = [&] (auto&& draw)
    {
        int runStart = 0, runPhase = phases[0];
        for (int i = 1; i <= numCols; ++i)
        {
            const int phase = i < numCols ? phases[(size_t) i] : -1;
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
        drawBoxedText (g, "Threshold " + juce::String (thresholdDb, 1) + " dB",
                       { area.getX() + 6.0f, centreY - h - 18.0f }, Colours::threshold);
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

        // Protect-Sperrzeit: Zonen nach jedem Peak, in denen kein neuer Attack beginnen kann
        auto forEachProtectZone = [&] (auto&& draw)
        {
            int runStart = -1;
            for (int i = 0; i <= numCols; ++i)
            {
                const bool active = i < numCols && history[(size_t) ((writeIndex + i) % numCols)].protectActive;
                if (active && runStart < 0) runStart = i;
                if (! active && runStart >= 0)
                {
                    draw (juce::Rectangle<float>::leftTopRightBottom (area.getX() + (float) runStart * colW, grLane.getY(),
                                                                      area.getX() + (float) i * colW,        grLane.getBottom()));
                    runStart = -1;
                }
            }
        };

        g.setColour (Colours::reduction.withAlpha (0.35f));
        g.fillPath (grFill);

        // Attack-/Release-Abschnitte der GR-Flaeche einfaerben (blau / gruen, Vollfarbe)
        g.saveState();
        g.reduceClipRegion (grFill);
        forEachPhaseRun ([&] (int phase, float x1, float x2)
        {
            // Vollfarbe: Blau = Attack, Gruen = Release (sofern in der Legende eingeschaltet)
            if (! isLayerVisible (phase == 1 ? layerAttack : layerRelease))
                return;
            g.setColour (phaseColour (phase));
            g.fillRect (juce::Rectangle<float>::leftTopRightBottom (x1, grLane.getY(), x2, grLane.getBottom()));
        });

        g.restoreState();

        g.setColour (Colours::reduction);
        g.strokePath (grLine, juce::PathStrokeType (3.0f, juce::PathStrokeType::mitered, juce::PathStrokeType::square));

        // Gelbe Markierung: hier hat der Audio-Teil einen Schlag erkannt.
        // (Waehrend Protect laeuft, wird kein neuer Schlag erkannt.)
        // Gezeichnet wird sie dort, wo der zugehoerige (blaue) Attack beginnt: Bei langem
        // Attack ist ein Schlag erst sicher, wenn die Kurve schon ein Stueck gestiegen ist.
        if (isLayerVisible (layerHit))
            for (int i = 1; i < numCols; ++i)
            {
                if (! history[(size_t) ((writeIndex + i) % numCols)].hitTrigger)
                    continue;
                int prevTurn = i - 1;
                while (prevTurn > 0 && history[(size_t) ((writeIndex + prevTurn) % numCols)].grTurn == 0)
                    --prevTurn;
                int nextTurn = i + 1;
                while (nextTurn < numCols - 1 && history[(size_t) ((writeIndex + nextTurn) % numCols)].grTurn == 0)
                    ++nextTurn;
                int mark = i;   // Beginn des blauen Abschnitts, der zu diesem Schlag gehoert
                for (int k = prevTurn; k <= nextTurn; ++k)
                    if (phases[(size_t) k] == 1) { mark = k; break; }
                const float x = area.getX() + (float) mark * colW;
                g.setColour (Colours::hit);
                g.drawLine (x, grLane.getY(), x, grLane.getBottom(), 1.5f);
                juce::Path marker;   // kleines Dreieck oben
                marker.addTriangle (x - 5.0f, grLane.getY(), x + 5.0f, grLane.getY(), x, grLane.getY() + 7.0f);
                g.fillPath (marker);
            }

        // Am Ende jedes Attacks (= Uebergang Blau -> Gruen) ist die Absenkung am groessten:
        // dort eine senkrechte (schwarze) Linie, damit man den hoechsten GR-Punkt direkt sieht.
        if (isLayerVisible (layerPeak))
        forEachPhaseRun ([&] (int phase, float, float x2)
        {
            if (phase != 1 || x2 >= area.getRight() - 0.5f)   // nur Attacks, die schon zu Ende sind
                return;

            // GR-Wert an dieser Stelle: oben schwarz bis zur Kurve, darunter blass grau bis zur Skala
            const int col = juce::jlimit (0, numCols - 1, juce::roundToInt ((x2 - area.getX()) / colW) - 1);
            const auto& f = history[(size_t) ((writeIndex + col) % numCols)];
            const float yPeak = grLane.getY() + grLane.getHeight() * juce::jlimit (0.0f, 1.0f, f.gainReductionDb / maxGrDb);

            g.setColour (juce::Colours::black);   // schwarz auf der farbigen Flaeche
            g.drawLine (x2, grLane.getY(), x2, yPeak, 2.0f);
            g.setColour (Colours::text.withAlpha (0.25f));
            g.drawLine (x2, yPeak, x2, grLane.getBottom(), 1.0f);
        });

        // Protect/Hold-Zeit: knallig pinke Schraffur UEBER allem anderen
        if (isLayerVisible (layerProtect))
            forEachProtectZone ([&] (juce::Rectangle<float> zone)
            {
                g.saveState();
                g.reduceClipRegion (zone.toNearestInt());
                g.setColour (Colours::protect);
                for (float x = zone.getX() - zone.getHeight(); x < zone.getRight(); x += 7.0f)
                    g.drawLine (x, zone.getBottom(), x + zone.getHeight(), zone.getY(), 1.5f);
                g.restoreState();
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
        drawBoxedText (g, "Gain Reduction", { grLane.getX() + 4.0f, grLane.getBottom() - 20.0f }, Colours::dimText, 11.0f);
    }

    // --- Legende ------------------------------------------------------------
    // Breite jedes Eintrags nach Textlaenge, damit alles in die Anzeige passt.
    // layer = -1: immer sichtbar; sonst per Klick an/aus (ausgeschaltet = gedimmt + durchgestrichen)
    struct Key { juce::Colour colour; const char* name; int layer; };
    const Key keys[] = {
        { Colours::input, "Eingang", -1 }, { Colours::accent, "Ausgang", -1 }, { Colours::reduction, "Reduktion", -1 },
        { Colours::attack, "Attack", layerAttack }, { Colours::release, "Release", layerRelease },
        { Colours::protect, "Protect/Hold", layerProtect }, { juce::Colours::black, "Peak", layerPeak },
        { Colours::hit, "Schlag", layerHit } };
    const juce::Font legendFont { juce::FontOptions (12.0f) };
    float legendW = 0.0f;
    for (auto& k : keys) legendW += 14.0f + juce::GlyphArrangement::getStringWidth (legendFont, k.name) + 10.0f;

    auto legend = juce::Rectangle<float> (area.getX() + 8.0f, area.getBottom() - 20.0f, legendW, 14.0f);
    g.setColour (Colours::background.withAlpha (0.75f));
    g.fillRect (legend.expanded (4.0f, 2.0f));
    g.setFont (legendFont);
    for (auto& k : keys)
    {
        const bool on = k.layer < 0 || isLayerVisible ((Layer) k.layer);
        const float textW = juce::GlyphArrangement::getStringWidth (legendFont, k.name) + 10.0f;
        const auto item = legend.removeFromLeft (14.0f + textW);
        if (k.layer >= 0)
            legendHitAreas[(size_t) k.layer] = item.expanded (2.0f, 3.0f);

        auto swatch = item.withWidth (10.0f).reduced (0.0f, 2.0f);
        g.setColour (k.colour.withMultipliedAlpha (on ? 1.0f : 0.3f));
        g.fillRect (swatch);
        if (k.layer == layerPeak)   // schwarzes Kaestchen braucht einen Rand
        {
            g.setColour (Colours::dimText.withMultipliedAlpha (on ? 1.0f : 0.3f));
            g.drawRect (swatch, 1.0f);
        }

        const auto textArea = item.withTrimmedLeft (14.0f);
        g.setColour (Colours::dimText.withMultipliedAlpha (on ? 1.0f : 0.35f));
        g.drawText (k.name, textArea, juce::Justification::centredLeft);
        if (! on)   // durchstreichen
            g.drawHorizontalLine ((int) textArea.getCentreY(), textArea.getX(),
                                  textArea.getX() + textW - 10.0f);
    }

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

//==============================================================================
// EnvelopeShapeEditor
//==============================================================================
EnvelopeShapeEditor::EnvelopeShapeEditor (juce::AudioProcessorValueTreeState& apvts)
{
    attackSide.name  = "Attack-Kurve";  attackSide.colour  = Colours::attack;  attackSide.isAttack  = true;
    releaseSide.name = "Release-Kurve"; releaseSide.colour = Colours::release; releaseSide.isAttack = false;

    // Verbindung zu den Parametern (inkl. Automation und Rueckgaengig in FL Studio)
    auto connect = [&] (Side& side, const char* id)
    {
        side.attachment = std::make_unique<juce::ParameterAttachment> (
            *apvts.getParameter (id), [this, &side] (float v) { side.value = v; repaint(); });
        side.attachment->sendInitialUpdate();
    };
    connect (attackSide,  "attackShape");
    connect (releaseSide, "releaseShape");

    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
}

juce::Rectangle<float> EnvelopeShapeEditor::sideArea (const Side& side) const
{
    auto area = getLocalBounds().toFloat();
    return side.isAttack ? area.removeFromLeft (area.getWidth() * 0.5f) : area.withTrimmedLeft (area.getWidth() * 0.5f);
}

EnvelopeShapeEditor::Side& EnvelopeShapeEditor::sideAt (juce::Point<float> p)
{
    return sideArea (attackSide).contains (p) ? attackSide : releaseSide;
}

void EnvelopeShapeEditor::paint (juce::Graphics& g)
{
    g.fillAll (Colours::panel);
    paintSide (g, attackSide);
    paintSide (g, releaseSide);

    g.setColour (Colours::grid.brighter (0.2f));
    g.drawRect (getLocalBounds(), 1);
    g.drawVerticalLine (getWidth() / 2, 0.0f, (float) getHeight());
}

void EnvelopeShapeEditor::paintSide (juce::Graphics& g, const Side& side)
{
    auto area = sideArea (side).reduced (8.0f, 6.0f);

    // Kopfzeile: Name + Wert
    auto header = area.removeFromTop (14.0f);
    g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
    g.setColour (side.colour);
    g.drawText (side.name, header, juce::Justification::centredLeft);
    g.setColour (Colours::dimText);
    g.setFont (juce::FontOptions (11.0f));
    const int v = juce::roundToInt (side.value);
    g.drawText (v == 0 ? juce::String ("0 %") : (v > 0 ? "+" : "") + juce::String (v) + " %",
                header, juce::Justification::centredRight);

    auto footer = area.removeFromBottom (12.0f);
    g.drawText (side.value > 0.5f ? "bauchig" : side.value < -0.5f ? "gestreckt" : "klassisch",
                footer, juce::Justification::centred);
    area.removeFromTop (4.0f);
    area.removeFromBottom (2.0f);

    // Raster
    g.setColour (Colours::grid);
    for (int i = 1; i < 4; ++i)
    {
        g.drawHorizontalLine ((int) (area.getY() + area.getHeight() * (float) i / 4.0f), area.getX(), area.getRight());
        g.drawVerticalLine   ((int) (area.getX() + area.getWidth()  * (float) i / 4.0f), area.getY(), area.getBottom());
    }

    // Kurve mit exakt derselben Formel wie im Audio-Teil berechnen:
    // Bewegung ueber 10 dB, Zeitachse = 1,5x die Zeit bis 90 %.
    const float n     = VisualKompressorProcessor::shapeExponent (side.value);
    const float scale = VisualKompressorProcessor::shapeRateScale (n);
    const float tEnd  = 1.5f * 2.302585f;
    const int   steps = 600;
    const float dt    = tEnd / (float) steps;

    auto toPoint = [&] (float t, float progress)   // progress 0 … 1
    {
        const float level = side.isAttack ? progress : 1.0f - progress;   // Attack steigt, Release faellt
        return juce::Point<float> (area.getX() + area.getWidth() * t / tEnd,
                                   area.getBottom() - area.getHeight() * level);
    };

    juce::Path curve, fill;
    float q = 1.0f;   // Restweg (1 = ganz am Anfang)
    juce::Point<float> handle;
    for (int i = 0; i <= steps; ++i)
    {
        const float t = (float) i * dt;
        const auto p = toPoint (t, 1.0f - q);
        if (i == 0) { curve.startNewSubPath (p); fill.startNewSubPath (area.getX(), area.getBottom()); }
        curve.lineTo (p);
        fill.lineTo (p);
        if (i == steps / 3) handle = p;   // Griff bei der Haelfte der 90-%-Zeit

        // ein Zeitschritt: dq = -scale * q^n * dt  (dieselbe Gleichung wie im Audio-Teil)
        q = juce::jmax (0.0f, q - dt * scale * std::pow (juce::jmax (q, 1.0e-4f), n));
    }
    fill.lineTo (area.getRight(), area.getBottom());
    fill.closeSubPath();

    g.setGradientFill (juce::ColourGradient (side.colour.withAlpha (0.45f), area.getX(), area.getY(),
                                             side.colour.withAlpha (0.05f), area.getX(), area.getBottom(), false));
    g.fillPath (fill);
    g.setColour (side.colour);
    g.strokePath (curve, juce::PathStrokeType (2.0f));

    // Griff
    const auto knob = juce::Rectangle<float> (9.0f, 9.0f).withCentre (handle);
    g.setColour (Colours::text);
    g.fillRect (knob);
    g.setColour (side.colour);
    g.drawRect (knob, 1.5f);
}

void EnvelopeShapeEditor::mouseDown (const juce::MouseEvent& e)
{
    dragging = &sideAt (e.position);
    dragStartValue = dragging->value;
    dragging->attachment->beginGesture();
}

void EnvelopeShapeEditor::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging == nullptr) return;
    // Die Kurve folgt der Maus: 1 Pixel = 1 %  (mit Shift feiner).
    // Attack steigt an: hoeherer Wert = Kurve hoeher -> Maus hoch = Wert hoch.
    // Release faellt ab: hoeherer Wert = Kurve tiefer -> Maus runter = Wert hoch.
    const float sensitivity = e.mods.isShiftDown() ? 0.2f : 1.0f;
    const float direction   = dragging->isAttack ? -1.0f : 1.0f;
    const float newValue = juce::jlimit (-100.0f, 100.0f,
                                         dragStartValue + direction * (float) e.getDistanceFromDragStartY() * sensitivity);
    dragging->attachment->setValueAsPartOfGesture (std::round (newValue));
}

void EnvelopeShapeEditor::mouseUp (const juce::MouseEvent&)
{
    if (dragging != nullptr)
        dragging->attachment->endGesture();
    dragging = nullptr;
}

void EnvelopeShapeEditor::mouseDoubleClick (const juce::MouseEvent& e)
{
    sideAt (e.position).attachment->setValueAsCompleteGesture (0.0f);   // zurueck auf Standard
}
