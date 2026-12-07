#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

//==============================================================================
VisualKompressorProcessor::VisualKompressorProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    thresholdParam = apvts.getRawParameterValue ("threshold");
    ratioParam     = apvts.getRawParameterValue ("ratio");
    kneeParam      = apvts.getRawParameterValue ("knee");
    attackParam    = apvts.getRawParameterValue ("attack");
    releaseParam   = apvts.getRawParameterValue ("release");
    makeupParam    = apvts.getRawParameterValue ("makeup");
    mixParam       = apvts.getRawParameterValue ("mix");
    typeParam      = apvts.getRawParameterValue ("type");
    attackShapeParam  = apvts.getRawParameterValue ("attackShape");
    releaseShapeParam = apvts.getRawParameterValue ("releaseShape");
    protectParam      = apvts.getRawParameterValue ("protect");
}

//==============================================================================
// Die Kompressor-Arten. Die Werte sind an die beruehmten Geraete angelehnt
// (keine exakten Kopien, sondern deren typisches Verhalten):
//   VCA     z. B. dbx 160 / SSL-Bus-Kompressor
//   FET     z. B. UREI 1176
//   Opto    z. B. Teletronix LA-2A
//   Roehre  z. B. Fairchild 670 / Manley Vari-Mu
//   Vintage Mischung: Rueckkopplung + Opto-Release + Band-/Trafo-Waerme
juce::StringArray VisualKompressorProcessor::getTypeNames()
{
    return { "Clean", "VCA", "FET",  "Opto",
             juce::String::fromUTF8 ("R\xc3\xb6hre (Vari-Mu)"), "Vintage" };
}

KompressorCharacter VisualKompressorProcessor::getCharacter (int typeIndex) noexcept
{
    KompressorCharacter c;   // Standard = Clean: alles neutral

    switch ((KompressorType) typeIndex)
    {
        case KompressorType::vca:
            c.rmsDetector = true;           // reagiert auf Lautheit, nicht auf jeden Spitzenwert
            break;

        case KompressorType::fet:
            c.feedback    = true;           // misst hinter dem Kompressor
            c.attackScale = 0.2f;           // 5x schneller als der Regler sagt (1176: 20 us ... 800 us)
            c.kneeScale   = 0.25f;          // fast hartes Knie, packt direkt zu
            c.drive = 1.4f; c.bias = 0.0f; c.saturation = 0.5f;  // ungerade Obertoene, "Biss"
            break;

        case KompressorType::opto:
            c.twoStageRelease = true;       // erst schnell, nach langer Kompression langsam
            c.attackMinMs = 10.0f;          // Licht-Zelle braucht etwas Zeit
            c.kneeAddDb   = 10.0f;          // sehr weicher Einsatz
            c.drive = 1.0f; c.bias = 0.15f; c.saturation = 0.25f;
            break;

        case KompressorType::tube:
            c.attackScale = 1.5f;
            c.attackMinMs = 0.5f;
            c.releaseScale = 1.5f;
            c.kneeAddDb   = 18.0f;          // Ratio waechst langsam mit dem Pegel
            c.drive = 1.8f; c.bias = 0.25f; c.saturation = 0.7f;  // gerade Obertoene = "warm"
            break;

        case KompressorType::vintage:
            c.feedback = true;
            c.twoStageRelease = true;
            c.attackMinMs = 1.0f;
            c.kneeAddDb   = 6.0f;
            c.drive = 1.5f; c.bias = 0.1f; c.saturation = 0.6f;
            c.lowpassHz = 12000.0f;         // Hoehen etwas abgerundet, wie Band/Trafo
            break;

        case KompressorType::clean:
        default:
            break;
    }
    return c;
}

float VisualKompressorProcessor::effectiveKneeDb (int typeIndex, float kneeDb) noexcept
{
    const auto c = getCharacter (typeIndex);
    return kneeDb * c.kneeScale + c.kneeAddDb;
}

//==============================================================================
// Hier werden alle Regler definiert: ID, Name, Bereich, Standardwert.
juce::AudioProcessorValueTreeState::ParameterLayout
VisualKompressorProcessor::createParameterLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> params;

    auto dB = [] (float v, int) { return String (v, 1) + " dB"; };
    auto ms = [] (float v, int)
    {
        if (v >= 1000.0f) return String (v / 1000.0f, 2) + " s";
        if (v < 1.0f)     return String (v * 1000.0f, 0) + String::fromUTF8 (" \xc2\xb5s");   // Mikrosekunden
        return v < 10.0f ? String (v, 2) + " ms" : String (v, 0) + " ms";
    };

    // Threshold: ab welchem Pegel komprimiert wird
    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { "threshold", 1 }, "Threshold",
        NormalisableRange<float> (-60.0f, 0.0f, 0.1f), -18.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction (dB)));

    // Ratio: wie stark komprimiert wird (4 = 4:1)
    NormalisableRange<float> ratioRange (1.0f, 20.0f, 0.1f);
    ratioRange.setSkewForCentre (4.0f);
    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { "ratio", 1 }, "Ratio", ratioRange, 4.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction (
            [] (float v, int) { return String (v, 1) + " : 1"; })));

    // Knee: wie weich der Uebergang um den Threshold ist
    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { "knee", 1 }, "Knee",
        NormalisableRange<float> (0.0f, 24.0f, 0.1f), 6.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction (dB)));

    // Attack: wie schnell der Kompressor zupackt
    // Bereich: 10 Mikrosekunden (FET-schnell) bis 1 Sekunde. Die gespeicherten Werte
    // sind echte Zeiten, alte Projekte laden also mit derselben Attack-Zeit.
    NormalisableRange<float> attackRange (0.01f, 1000.0f, 0.01f);
    attackRange.setSkewForCentre (10.0f);
    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { "attack", 1 }, "Attack", attackRange, 10.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction (ms)));

    // Release: wie schnell er wieder loslaesst
    // Bereich: 1 ms bis 5 Sekunden
    NormalisableRange<float> releaseRange (1.0f, 5000.0f, 0.1f);
    releaseRange.setSkewForCentre (150.0f);
    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { "release", 1 }, "Release", releaseRange, 150.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction (ms)));

    // Makeup Gain: Lautstaerke nach der Kompression wieder anheben
    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { "makeup", 1 }, "Makeup",
        NormalisableRange<float> (-12.0f, 24.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction (dB)));

    // Mix: Dry/Wet fuer Parallelkompression (100 % = nur komprimiert)
    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { "mix", 1 }, "Mix",
        NormalisableRange<float> (0.0f, 100.0f, 1.0f), 100.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction (
            [] (float v, int) { return String (roundToInt (v)) + " %"; })));

    // Typ: welche Art Kompressor (Clean = wie bisher, damit alte Projekte gleich klingen)
    params.push_back (std::make_unique<AudioParameterChoice> (
        ParameterID { "type", 1 }, "Type", getTypeNames(), 0));

    // Form der Attack- und Release-Kurve (0 = klassisch, wie bisher)
    auto shapeText = [] (float v, int)
    {
        const int i = roundToInt (v);
        if (i == 0) return String ("0 % (Standard)");
        return (i > 0 ? "+" : "") + String (i) + " %";
    };
    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { "attackShape", 1 }, "Attack Curve",
        NormalisableRange<float> (-100.0f, 100.0f, 1.0f), 0.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction (shapeText)));
    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { "releaseShape", 1 }, "Release Curve",
        NormalisableRange<float> (-100.0f, 100.0f, 1.0f), 0.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction (shapeText)));

    // Protect: Sperrzeit nach jedem Peak, in der kein neuer Attack beginnen kann (0 = aus)
    NormalisableRange<float> protectRange (0.0f, 2000.0f, 0.1f);
    protectRange.setSkewForCentre (100.0f);
    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { "protect", 1 }, "Protect", protectRange, 0.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction (
            [ms] (float v, int i) { return v < 0.05f ? String ("Aus") : ms (v, i); })));

    return { params.begin(), params.end() };
}

//==============================================================================
void VisualKompressorProcessor::prepareToPlay (double newSampleRate, int)
{
    sampleRate = newSampleRate;
    envelopeDb = 0.0f;

    // Filter- und Messkonstanten fuer die Kompressor-Typen
    const float fs = (float) sampleRate;
    dcCoeff         = 1.0f - juce::MathConstants<float>::twoPi * 5.0f / fs;   // DC-Filter bei 5 Hz
    rmsCoeff        = std::exp (-1.0f / (0.010f * fs));                       // RMS-Fenster ~10 ms
    slowAttackCoeff = std::exp (-1.0f / (0.300f * fs));                       // Opto "laedt" in ~300 ms
    resetCharacterState();

    // Wie viele Samples ergeben eine Spalte der Wellenform-Anzeige?
    samplesPerFrame = juce::jmax (1, (int) (sampleRate * scopeSeconds / scopeColumns));
    samplesInFrame  = 0;
    pendingFrame    = {};

    makeupGainSmoothed.reset (sampleRate, 0.05);
    makeupGainSmoothed.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (makeupParam->load()));
    mixSmoothed.reset (sampleRate, 0.05);
    mixSmoothed.setCurrentAndTargetValue (mixParam->load() / 100.0f);
}

bool VisualKompressorProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // Mono oder Stereo, Ein- und Ausgang muessen gleich sein
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return out == layouts.getMainInputChannelSet();
}

//==============================================================================
// Die Kennlinie eines Kompressors (mit "Soft Knee"), alles in dB.
// Gibt zurueck, um wie viel dB der Pegel abgesenkt werden soll (>= 0).
float VisualKompressorProcessor::computeGainReductionDb (float inputDb, float thresholdDb,
                                                         float ratio, float kneeDb) noexcept
{
    const float overshoot = inputDb - thresholdDb;
    const float slope     = 1.0f - 1.0f / ratio;

    if (kneeDb > 0.0f && std::abs (overshoot) <= kneeDb * 0.5f)
    {
        // Im Knie: weicher (quadratischer) Uebergang
        const float x = overshoot + kneeDb * 0.5f;
        return slope * x * x / (2.0f * kneeDb);
    }

    if (overshoot > 0.0f)
        return slope * overshoot;   // ueber dem Threshold: normal komprimieren

    return 0.0f;                    // unter dem Threshold: nichts tun
}

//==============================================================================
void VisualKompressorProcessor::resetCharacterState() noexcept
{
    slowEnvelopeDb  = 0.0f;
    peakArmed          = false;
    peakExtremeDb      = 0.0f;
    lockoutSamplesLeft = 0;
    rmsState        = 0.0f;
    feedbackLevelDb = -120.0f;
    dcX1.fill (0.0f);
    dcY1.fill (0.0f);
    lowpassState.fill (0.0f);
}

// Saettigung mit Kennlinie tanh. Kleine Pegel bleiben (fast) gleich, grosse
// werden sanft rund gedrueckt. bias > 0 macht die Kurve unsymmetrisch: dann
// entstehen gerade Obertoene (2., 4. ...) wie bei einer Roehre.
static inline float saturate (float x, float drive, float bias) noexcept
{
    const float t = std::tanh (drive * bias);
    return (std::tanh (drive * (x + bias)) - t) / (drive * (1.0f - t * t));
}

void VisualKompressorProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numChannels = juce::jmin (getTotalNumInputChannels(), 2);
    const int numSamples  = buffer.getNumSamples();

    // Ueberzaehlige Ausgangskanaele stummschalten
    for (int ch = numChannels; ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    // Typ holen; bei einem Wechsel die internen Zustaende zuruecksetzen
    const int type = juce::jlimit (0, numTypes - 1, (int) typeParam->load());
    if (type != lastType)
    {
        resetCharacterState();
        lastType = type;
    }
    const auto character = getCharacter (type);

    // Aktuelle Reglerwerte holen (durch den Typ angepasst)
    const float thresholdDb = thresholdParam->load();
    const float ratio       = ratioParam->load();
    const float kneeDb      = effectiveKneeDb (type, kneeParam->load());
    const float attackMs    = juce::jmax (character.attackMinMs, attackParam->load() * character.attackScale);
    float       releaseMs   = releaseParam->load() * character.releaseScale;
    makeupGainSmoothed.setTargetValue (juce::Decibels::decibelsToGain (makeupParam->load()));
    mixSmoothed.setTargetValue (mixParam->load() / 100.0f);

    // Zweistufiges Release: der schnelle Teil ist kuerzer, der langsame viel laenger
    const float slowReleaseMs = releaseMs * 6.0f;
    if (character.twoStageRelease)
        releaseMs *= 0.5f;

    // Attack/Release in Glaettungskoeffizienten umrechnen
    const float fs = (float) sampleRate;
    const float attackCoeff      = std::exp (-1.0f / (0.001f * attackMs      * fs));
    const float releaseCoeff     = std::exp (-1.0f / (0.001f * releaseMs     * fs));
    const float slowReleaseCoeff = std::exp (-1.0f / (0.001f * slowReleaseMs * fs));

    // Protect-Sperrzeit in Samples
    protectSamples = (int) (protectParam->load() * 0.001f * fs);

    // Kurvenform fuer Attack und Release
    const float attackN       = shapeExponent (attackShapeParam->load());
    const float releaseN      = shapeExponent (releaseShapeParam->load());
    const float attackScaleN  = shapeRateScale (attackN);
    const float releaseScaleN = shapeRateScale (releaseN);

    // Tiefpass (Vintage): einfacher 1-Pol-Filter
    const float lowpassCoeff = character.lowpassHz > 0.0f
        ? std::exp (-juce::MathConstants<float>::twoPi * character.lowpassHz / fs) : 0.0f;

    for (int i = 0; i < numSamples; ++i)
    {
        // 1) Eingangspegel messen: lautester Kanal (Stereo-Link, damit das Panorama stabil bleibt)
        float peak = 0.0f;
        for (int ch = 0; ch < numChannels; ++ch)
            peak = std::max (peak, std::abs (buffer.getReadPointer (ch)[i]));

        const float inputDb = juce::Decibels::gainToDecibels (peak, -120.0f);

        // 2) Gewuenschte Reduktion bestimmen
        float targetReductionDb = 0.0f;
        float coeffLimit        = 1.0f;   // nur fuer Rueckkopplung (siehe unten)

        if (character.feedback)
        {
            // Rueckkopplung (FET/Vintage): der Kompressor "hoert" sein eigenes Ergebnis.
            // Mit Faktor (Ratio - 1) ergibt sich im Ruhezustand exakt die eingestellte Ratio.
            // (Kennlinie mit Ratio 2 hat Steigung 0.5, mal 2 = reine Knie-Form)
            const float overDb = computeGainReductionDb (feedbackLevelDb, thresholdDb, 2.0f, kneeDb) * 2.0f;
            targetReductionDb = (ratio - 1.0f) * overDb;

            // Damit die Schleife nicht schwingt, darf ein Schritt nicht zu gross sein
            coeffLimit = 1.0f / ratio;
        }
        else
        {
            float detectorDb = inputDb;
            if (character.rmsDetector)
            {
                // RMS: Mittelwert der Leistung ueber ~10 ms. +3 dB, damit ein Sinus
                // denselben Wert hat wie bei der Spitzenmessung.
                float sum = 0.0f;
                for (int ch = 0; ch < numChannels; ++ch)
                {
                    const float s = buffer.getReadPointer (ch)[i];
                    sum += s * s;
                }
                rmsState = rmsCoeff * rmsState + (1.0f - rmsCoeff) * (sum / (float) juce::jmax (1, numChannels));
                detectorDb = juce::Decibels::gainToDecibels (std::sqrt (rmsState), -120.0f) + 3.0103f;
            }
            targetReductionDb = computeGainReductionDb (detectorDb, thresholdDb, ratio, kneeDb);
        }

        // 3) Glaetten: schnell rein (Attack), langsam raus (Release)
        //    Die Kurvenform bestimmt, wie die Geschwindigkeit vom Restweg abhaengt.
        float distance = targetReductionDb - envelopeDb;

        // Protect: Nach einem Peak darf waehrend der Sperrzeit kein neuer Attack
        // beginnen. Die Absenkung steigt nicht weiter (neue Peaks rutschen durch),
        // loslassen (Release) darf sie aber normal.
        bool lockedNow = false;
        if (lockoutSamplesLeft > 0)
        {
            --lockoutSamplesLeft;
            lockedNow = true;
            if (distance > 0.0f)
                distance = 0.0f;
        }

        const bool  attacking = distance > 0.0f;
        const float fraction = shapedFraction (distance,
                                               1.0f - (attacking ? attackCoeff : releaseCoeff),
                                               attacking ? attackN : releaseN,
                                               attacking ? attackScaleN : releaseScaleN);
        envelopeDb += juce::jmin (fraction, coeffLimit) * distance;

        // Peak-Erkennung ("Trigger"): Die Absenkung ist gestiegen und faellt jetzt
        // wieder um mehr als 0,5 dB -> der hoechste Punkt ist vorbei. Das ist die
        // weisse Linie in der Anzeige. Danach startet die Protect-Sperrzeit.
        bool triggeredNow = false;
        constexpr float triggerHysteresisDb = 0.5f;
        if (peakArmed)
        {
            peakExtremeDb = std::max (peakExtremeDb, envelopeDb);
            if (envelopeDb < peakExtremeDb - triggerHysteresisDb)
            {
                triggeredNow       = true;
                peakArmed          = false;
                peakExtremeDb      = envelopeDb;
                lockoutSamplesLeft = protectSamples;
            }
        }
        else
        {
            peakExtremeDb = std::min (peakExtremeDb, envelopeDb);
            if (envelopeDb > peakExtremeDb + triggerHysteresisDb)
            {
                peakArmed     = true;      // neuer Attack hat begonnen
                peakExtremeDb = envelopeDb;
            }
        }

        float reductionDb = envelopeDb;
        if (character.twoStageRelease)
        {
            // Langsamer Speicher: laedt sich nur bei laenger anhaltender Kompression auf
            // und haelt dann die Haelfte der Reduktion laenger fest (wie eine Opto-Zelle).
            const float sc = envelopeDb > slowEnvelopeDb ? slowAttackCoeff : slowReleaseCoeff;
            slowEnvelopeDb = sc * slowEnvelopeDb + (1.0f - sc) * envelopeDb;
            reductionDb = juce::jmax (envelopeDb, 0.5f * slowEnvelopeDb);
        }

        // 4) Gain anwenden, faerben, Makeup und Mix
        const float compGain = juce::Decibels::decibelsToGain (-reductionDb);
        const float makeup   = makeupGainSmoothed.getNextValue();
        const float wet      = mixSmoothed.getNextValue();

        float outPeak = 0.0f, compressedPeak = 0.0f;
        for (int ch = 0; ch < numChannels; ++ch)
        {
            float* data     = buffer.getWritePointer (ch);
            const float dry = data[i];
            float y         = dry * compGain;
            compressedPeak  = std::max (compressedPeak, std::abs (y));

            if (character.saturation > 0.0f)
            {
                y += character.saturation * (saturate (y, character.drive, character.bias) - y);

                // DC-Filter: unsymmetrische Saettigung erzeugt einen Gleichanteil
                const float hp = y - dcX1[(size_t) ch] + dcCoeff * dcY1[(size_t) ch];
                dcX1[(size_t) ch] = y;
                dcY1[(size_t) ch] = hp;
                y = hp;
            }

            if (lowpassCoeff > 0.0f)
            {
                auto& s = lowpassState[(size_t) ch];
                s = y + lowpassCoeff * (s - y);
                y = s;
            }

            data[i] = dry * (1.0f - wet) + y * makeup * wet;
            outPeak = std::max (outPeak, std::abs (data[i]));
        }

        feedbackLevelDb = juce::Decibels::gainToDecibels (compressedPeak, -120.0f);

        // 5) Fuer die Anzeige sammeln: pro Spalte Spitzenwerte + groesste Reduktion
        pendingFrame.inputPeak       = std::max (pendingFrame.inputPeak, peak);
        pendingFrame.outputPeak      = std::max (pendingFrame.outputPeak, outPeak);
        pendingFrame.gainReductionDb = std::max (pendingFrame.gainReductionDb, reductionDb);
        pendingFrame.peakTrigger     = pendingFrame.peakTrigger || triggeredNow;
        pendingFrame.protectActive   = pendingFrame.protectActive || lockedNow;

        if (++samplesInFrame >= samplesPerFrame)
        {
            // Attack oder Release? Netto-Aenderung der Absenkung ueber diese Spalte
            pendingFrame.grChangeDb = reductionDb - frameStartReductionDb;
            frameStartReductionDb   = reductionDb;
            scopeFifo.push (pendingFrame);   // lock-frei, kein new/malloc
            pendingFrame   = {};
            samplesInFrame = 0;
        }
    }
}

//==============================================================================
juce::AudioProcessorEditor* VisualKompressorProcessor::createEditor()
{
    return new VisualKompressorEditor (*this);
}

void VisualKompressorProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void VisualKompressorProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
// Diese Funktion erzeugt das Plugin, wenn FL Studio es laedt.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VisualKompressorProcessor();
}
