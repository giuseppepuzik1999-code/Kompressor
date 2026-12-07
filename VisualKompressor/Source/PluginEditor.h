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

    // Eckige Knoepfe (z. B. SYNC)
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& backgroundColour,
                               bool isMouseOverButton, bool isButtonDown) override;
};

//==============================================================================
// Ein Drehregler mit Beschriftung darueber, verbunden mit einem Parameter.
//==============================================================================
struct LabeledKnob : public juce::Component
{
    LabeledKnob (juce::AudioProcessorValueTreeState& apvts,
                 const juce::String& paramId, const juce::String& labelText);

    void resized() override;
    void setAccentColour (juce::Colour c);   // Farbe von Skala und Beschriftung

    juce::Slider slider;
    juce::Label  label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

//==============================================================================
// Typ-Auswahl als Schalter: Klick rechts = naechster Typ, Klick links = vorheriger,
// Mausrad = durchblaettern. Punkte darunter zeigen, wo man gerade ist.
//==============================================================================
class TypeSelector : public juce::Component
{
public:
    explicit TypeSelector (juce::AudioProcessorValueTreeState& apvts);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    int getIndex() const noexcept { return index; }
    std::function<void()> onChange;

private:
    void step (int delta);   // +1 = naechster, -1 = vorheriger (rundherum)

    juce::StringArray names;
    int   index = 0;
    float wheelAccumulator = 0.0f;
    std::unique_ptr<juce::ParameterAttachment> attachment;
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

    LabeledKnob threshold, ratio, knee, attack, release, makeup, mix, protect, protectNote;

    // SYNC-Schalter fuer Protect: an = Notenwert (1/4 usw.) im Songtempo statt ms
    juce::TextButton protectSyncButton { "SYNC" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> protectSyncAttachment;
    void updateProtectSyncView();

    // Typ-Auswahl (Clean, VCA, FET, Opto, Roehre, Vintage) + kurze Erklaerung
    TypeSelector   typeSelector;
    juce::Label    typeLabel, typeInfo;

    // Rahmen der Regler-Gruppen (werden in resized() berechnet, in paint() gezeichnet)
    juce::Rectangle<int> groupLevel, groupTime, groupOutput;
    void updateTypeInfo();

    // Geglaettete Werte nur fuer die Anzeige
    float displayInputDb = -120.0f;
    float displayGrDb    = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VisualKompressorEditor)
};
