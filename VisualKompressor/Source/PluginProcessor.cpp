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
    protectSyncParam  = apvts.getRawParameterValue ("protectSync");
    protectNoteParam  = apvts.getRawParameterValue ("protectNote");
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

    // Protect im Tempo-Sync (Standard aus): dann gilt der Notenwert statt der ms-Zeit
    params.push_back (std::make_unique<AudioParameterBool> (
        ParameterID { "protectSync", 1 }, "Protect Sync", false));
    params.push_back (std::make_unique<AudioParameterChoice> (
        ParameterID { "protectNote", 1 }, "Protect Note", getProtectNoteNames(), defaultProtectNote));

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
    detectorHoldSamples = (int) (0.010f * fs);                                // Spitzenwert 10 ms halten
    detectorDecayCoeff  = std::exp (-1.0f / (0.002f * fs));                   // danach in ~2 ms abfallen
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
    protectSamplesLeft = 0;
    grRising           = false;
    shapeRefDb         = 0.0f;
    envAttacking       = false;
    detectorHeld       = 0.0f;
    detectorHoldLeft   = 0;
    feedbackHeld       = 0.0f;
    feedbackHoldLeft   = 0;
    grHold.fill (0.0f);
    grExtremeDb        = 0.0f;
    samplesSinceHit    = 1 << 30;
    hitCapDb           = 0.0f;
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

// Spitzenwert-Halter: steigt sofort, haelt holdSamples lang, faellt dann schnell ab.
float VisualKompressorProcessor::holdPeak (float x, float& held, int& holdLeft) const noexcept
{
    if (x >= held)
    {
        held = x;
        holdLeft = detectorHoldSamples;
    }
    else if (holdLeft > 0)
        --holdLeft;
    else
        held = std::max (x, held * detectorDecayCoeff);
    return held;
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

    // Protect-Zeit in Samples; dazu: wie lange der erste Schlag noch angepackt werden darf
    // Tempo vom Host holen (FL Studio liefert es ueber den PlayHead)
    if (auto* playHead = getPlayHead())
        if (auto pos = playHead->getPosition())
            if (auto bpm = pos->getBpm())
                if (*bpm > 1.0)
                    hostBpm = *bpm;

    float protectMs = protectParam->load();
    if (protectSyncParam->load() > 0.5f)
        protectMs = (float) (protectNoteQuarters ((int) protectNoteParam->load()) * 60000.0 / hostBpm);

    protectSamples    = (int) (protectMs * 0.001f * fs);
    hitCaptureSamples = (int) (0.015f * fs);
    hitRiseSamples    = hitCaptureSamples + (int) (attackMs * 0.001f * fs);   // erster Schlag: max. 15 ms + Attack-Zeit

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

        // Spitzenwert halten: Ein Ton schwingt ja staendig durch null. Ohne Halten wuerde der
        // Kompressor nur in den Wellenspitzen zupacken und dazwischen schon wieder loslassen.
        // Dann haengt die echte Attack-Zeit von Tonhoehe und Pegel ab (tiefe Toene/leise =
        // traeger). Gehalten wird 10 ms (reicht fuer Toene ab ~50 Hz), danach faellt der Wert
        // schnell auf den aktuellen Pegel.
        const float inputDb = juce::Decibels::gainToDecibels (holdPeak (peak, detectorHeld, detectorHoldLeft), -120.0f);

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
        // Protect (Sperrzeit ab dem erkannten Schlag, Erkennung siehe unten bei der Anzeige).
        //  In der Protect-Zeit
        //  - darf der Kompressor den ersten Schlag noch fertig anpacken (hoechstens
        //    15 ms + Attack-Zeit, nur bis zu dessen eigenem Pegel),
        //  - danach kann kein neuer Attack beginnen: weitere Schlaege rutschen durch.
        //  Loslassen (Release) ist immer erlaubt.
        bool lockedNow = false;
        if (samplesSinceHit < (1 << 30))
            ++samplesSinceHit;
        if (samplesSinceHit <= hitCaptureSamples)
            hitCapDb = std::max (hitCapDb, targetReductionDb);   // Pegel des ersten Schlags merken

        if (protectSamplesLeft > 0)
        {
            --protectSamplesLeft;
            lockedNow = true;

            targetReductionDb = std::min (targetReductionDb, hitCapDb);
            if (samplesSinceHit > hitRiseSamples)
                targetReductionDb = std::min (targetReductionDb, envelopeDb);   // kein neuer Attack mehr
        }

        const float distance = targetReductionDb - envelopeDb;
        const bool  attacking = distance > 0.0f;
        // Weg zu Beginn dieser Bewegung merken (fuer die Kurvenform)
        if (attacking != envAttacking && std::abs (distance) > 1.0e-3f)
        {
            envAttacking = attacking;
            shapeRefDb   = std::abs (distance);
        }
        shapeRefDb = std::max (shapeRefDb, std::abs (distance));
        const float fraction = shapedFraction (distance, shapeRefDb,
                                               1.0f - (attacking ? attackCoeff : releaseCoeff),
                                               attacking ? attackN : releaseN,
                                               attacking ? attackScaleN : releaseScaleN);
        envelopeDb += juce::jmin (fraction, coeffLimit) * distance;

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

        feedbackLevelDb = juce::Decibels::gainToDecibels (holdPeak (compressedPeak, feedbackHeld, feedbackHoldLeft), -120.0f);

        // 5) Fuer die Anzeige sammeln: pro Spalte Spitzenwerte + groesste Reduktion
        pendingFrame.inputPeak       = std::max (pendingFrame.inputPeak, peak);
        pendingFrame.outputPeak      = std::max (pendingFrame.outputPeak, outPeak);
        pendingFrame.gainReductionDb = std::max (pendingFrame.gainReductionDb, reductionDb);
        pendingFrame.protectActive   = pendingFrame.protectActive || lockedNow;

        if (++samplesInFrame >= samplesPerFrame)
        {
            // Schlag-Erkennung (gelbe Linie) und Attack/Release-Wendepunkte fuer die Anzeige
            // (blau/gruen), beides aus derselben Rechnung. Die GR-Kurve (lautester Wert pro Spalte) wird in Anstiege und
            // Abfaelle zerlegt. Steigt sie nach einem Tal um mehr als die Hysterese, beginnt
            // ein neuer Attack = ein Schlag. Waehrend Protect laeuft, zaehlt kein neuer Schlag.
            {
                // Hoechster Wert der letzten ~27 ms: so zaehlt das Wackeln der GR bei tiefen
                // Toenen und sehr kurzem Release (der Kompressor folgt dann jeder Schwingung)
                // nicht als neuer Schlag.
                grHold[(size_t) grHoldPos] = pendingFrame.gainReductionDb;
                grHoldPos = (grHoldPos + 1) % (int) grHold.size();
                const float g = *std::max_element (grHold.begin(), grHold.end());
                if (grRising)
                {
                    if (grProgress (g, grStallRefDb)) { grStallRefDb = g; grStallCount = 0; }
                    else                              ++grStallCount;

                    if (g >= grExtremeDb)                                  grExtremeDb = g;
                    else if (g < grExtremeDb - turnHysteresisDb (grExtremeDb)) { grRising = false; grExtremeDb = g; pendingFrame.grTurn = -1; }

                    if (grRising && grStallCount >= grStallColumns)       { grRising = false; grExtremeDb = g; pendingFrame.grTurn = -1; }   // Plateau
                }
                else
                {
                    if (g <= grExtremeDb)                                  grExtremeDb = g;
                    else if (g > grExtremeDb + turnHysteresisDb (grExtremeDb))
                    {
                        grRising = true;
                        grExtremeDb = g;
                        pendingFrame.grTurn = 1;
                        grStallRefDb = g;
                        grStallCount = 0;
                        if (protectSamplesLeft <= 0)
                        {
                            pendingFrame.hitTrigger = true;
                            samplesSinceHit    = 0;
                            hitCapDb           = targetReductionDb;
                            protectSamplesLeft = protectSamples;   // 0 = Protect aus
                        }
                    }
                }
            }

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
