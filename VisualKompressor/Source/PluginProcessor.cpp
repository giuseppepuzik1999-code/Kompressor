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
}

//==============================================================================
// Hier werden alle Regler definiert: ID, Name, Bereich, Standardwert.
juce::AudioProcessorValueTreeState::ParameterLayout
VisualKompressorProcessor::createParameterLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> params;

    auto dB = [] (float v, int) { return String (v, 1) + " dB"; };
    auto ms = [] (float v, int) { return v < 10.0f ? String (v, 2) + " ms" : String (v, 0) + " ms"; };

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
    NormalisableRange<float> attackRange (0.1f, 200.0f, 0.01f);
    attackRange.setSkewForCentre (10.0f);
    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { "attack", 1 }, "Attack", attackRange, 10.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction (ms)));

    // Release: wie schnell er wieder loslaesst
    NormalisableRange<float> releaseRange (5.0f, 2000.0f, 0.1f);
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

    return { params.begin(), params.end() };
}

//==============================================================================
void VisualKompressorProcessor::prepareToPlay (double newSampleRate, int)
{
    sampleRate = newSampleRate;
    envelopeDb = 0.0f;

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
void VisualKompressorProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numChannels = getTotalNumInputChannels();
    const int numSamples  = buffer.getNumSamples();

    // Ueberzaehlige Ausgangskanaele stummschalten
    for (int ch = numChannels; ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    // Aktuelle Reglerwerte holen
    const float thresholdDb = thresholdParam->load();
    const float ratio       = ratioParam->load();
    const float kneeDb      = kneeParam->load();
    const float attackMs    = attackParam->load();
    const float releaseMs   = releaseParam->load();
    makeupGainSmoothed.setTargetValue (juce::Decibels::decibelsToGain (makeupParam->load()));
    mixSmoothed.setTargetValue (mixParam->load() / 100.0f);

    // Attack/Release in Glaettungskoeffizienten umrechnen
    const float attackCoeff  = std::exp (-1.0f / (0.001f * attackMs  * (float) sampleRate));
    const float releaseCoeff = std::exp (-1.0f / (0.001f * releaseMs * (float) sampleRate));

    for (int i = 0; i < numSamples; ++i)
    {
        // 1) Pegel messen: lautester Kanal (Stereo-Link, damit das Panorama stabil bleibt)
        float peak = 0.0f;
        for (int ch = 0; ch < numChannels; ++ch)
            peak = std::max (peak, std::abs (buffer.getReadPointer (ch)[i]));

        const float inputDb = juce::Decibels::gainToDecibels (peak, -120.0f);

        // 2) Gewuenschte Reduktion laut Kennlinie
        const float targetReductionDb = computeGainReductionDb (inputDb, thresholdDb, ratio, kneeDb);

        // 3) Glaetten: schnell rein (Attack), langsam raus (Release)
        const float coeff = targetReductionDb > envelopeDb ? attackCoeff : releaseCoeff;
        envelopeDb = coeff * envelopeDb + (1.0f - coeff) * targetReductionDb;

        // 4) Gain anwenden
        const float compGain = juce::Decibels::decibelsToGain (-envelopeDb) * makeupGainSmoothed.getNextValue();
        const float wet      = mixSmoothed.getNextValue();

        float outPeak = 0.0f;
        for (int ch = 0; ch < numChannels; ++ch)
        {
            float* data   = buffer.getWritePointer (ch);
            const float dry = data[i];
            data[i] = dry * (1.0f - wet) + dry * compGain * wet;
            outPeak = std::max (outPeak, std::abs (data[i]));
        }

        // 5) Fuer die Anzeige sammeln: pro Spalte Spitzenwerte + groesste Reduktion
        pendingFrame.inputPeak       = std::max (pendingFrame.inputPeak, peak);
        pendingFrame.outputPeak      = std::max (pendingFrame.outputPeak, outPeak);
        pendingFrame.gainReductionDb = std::max (pendingFrame.gainReductionDb, envelopeDb);

        if (++samplesInFrame >= samplesPerFrame)
        {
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
