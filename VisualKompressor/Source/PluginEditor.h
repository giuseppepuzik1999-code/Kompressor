#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "Visualisers.h"

//==============================================================================
// Ein Drehregler mit Beschriftung darueber, verbunden mit einem Parameter.
//==============================================================================
struct LabeledKnob : public juce::Component
{
    LabeledKnob (juce::AudioProcessorValueTreeState& apvts,
                 const juce::String& paramId, const juce::String& labelText);

    void resized() override;

    juce::Slider slider;
    juce::Label  label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

//==============================================================================
class VisualKompressorEditor : public juce::AudioProcessorEditor,
                               private juce::Timer
{
public:
    explicit VisualKompressorEditor (VisualKompressorProcessor&);
    ~VisualKompressorEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    VisualKompressorProcessor& processor;

    WaveformScope      scope;
    TransferCurve      curve;
    GainReductionMeter grMeter;

    LabeledKnob threshold, ratio, knee, attack, release, makeup, mix;

    // Typ-Auswahl (Clean, VCA, FET, Opto, Roehre, Vintage) + kurze Erklaerung
    juce::ComboBox typeBox;
    juce::Label    typeLabel, typeInfo;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> typeAttachment;
    void updateTypeInfo();

    // Geglaettete Werte nur fuer die Anzeige
    float displayInputDb = -120.0f;
    float displayGrDb    = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VisualKompressorEditor)
};
