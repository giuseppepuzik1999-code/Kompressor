#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "Visualisers.h"

//==============================================================================
// Eigenes Aussehen: Regler wie echte Drehknoepfe, alles mit eckigen Kanten.
//==============================================================================
struct KompressorLookAndFeel : public juce::LookAndFeel_V4
{
    KompressorLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPos, float startAngle, float endAngle, juce::Slider&) override;

    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH, juce::ComboBox&) override;

    void drawPopupMenuBackground (juce::Graphics&, int width, int height) override;
};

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
    ~VisualKompressorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    VisualKompressorProcessor& processor;
    KompressorLookAndFeel lookAndFeel;   // muss VOR allen Reglern stehen (wird zuerst gebaut, zuletzt geloescht)

    WaveformScope      scope;
    TransferCurve      curve;
    GainReductionMeter grMeter;
    EnvelopeShapeEditor shapeEditor;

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
