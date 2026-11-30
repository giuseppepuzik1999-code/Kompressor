#include "PluginEditor.h"

//==============================================================================
LabeledKnob::LabeledKnob (juce::AudioProcessorValueTreeState& apvts,
                          const juce::String& paramId, const juce::String& labelText)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 20);
    slider.setColour (juce::Slider::rotarySliderFillColourId,    Colours::accent);
    slider.setColour (juce::Slider::rotarySliderOutlineColourId, Colours::panel.brighter (0.2f));
    slider.setColour (juce::Slider::thumbColourId,               Colours::text);
    slider.setColour (juce::Slider::textBoxTextColourId,         Colours::text);
    slider.setColour (juce::Slider::textBoxOutlineColourId,      juce::Colours::transparentBlack);
    addAndMakeVisible (slider);

    label.setText (labelText, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setColour (juce::Label::textColourId, Colours::dimText);
    addAndMakeVisible (label);

    // Verbindet den Regler mit dem Parameter (inkl. Automation in FL Studio)
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, paramId, slider);
}

void LabeledKnob::resized()
{
    auto area = getLocalBounds();
    label.setBounds (area.removeFromTop (20));
    slider.setBounds (area);
}

//==============================================================================
VisualKompressorEditor::VisualKompressorEditor (VisualKompressorProcessor& p)
    : AudioProcessorEditor (&p), processor (p),
      threshold (p.apvts, "threshold", "Threshold"),
      ratio     (p.apvts, "ratio",     "Ratio"),
      knee      (p.apvts, "knee",      "Knee"),
      attack    (p.apvts, "attack",    "Attack"),
      release   (p.apvts, "release",   "Release"),
      makeup    (p.apvts, "makeup",    "Makeup"),
      mix       (p.apvts, "mix",       "Mix")
{
    addAndMakeVisible (scope);
    addAndMakeVisible (curve);
    addAndMakeVisible (grMeter);

    for (auto* knob : { &threshold, &ratio, &knee, &attack, &release, &makeup, &mix })
        addAndMakeVisible (knob);

    setSize (980, 520);
    startTimerHz (60);   // Anzeigen 60x pro Sekunde aktualisieren
}

void VisualKompressorEditor::paint (juce::Graphics& g)
{
    g.fillAll (Colours::background);

    auto titleArea = getLocalBounds().removeFromTop (44).reduced (16, 0);
    g.setColour (Colours::text);
    g.setFont (juce::FontOptions (20.0f, juce::Font::bold));
    g.drawText ("VISUAL KOMPRESSOR", titleArea, juce::Justification::centredLeft);

    g.setColour (Colours::dimText);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText ("Bebe Audio", titleArea, juce::Justification::centredRight);
}

void VisualKompressorEditor::resized()
{
    auto area = getLocalBounds().reduced (12);
    area.removeFromTop (36);   // Platz fuer den Titel

    // Oben: Wellenform | Kurve | GR-Balken
    auto visRow = area.removeFromTop (310);
    grMeter.setBounds (visRow.removeFromRight (60));
    visRow.removeFromRight (8);
    curve.setBounds (visRow.removeFromRight (visRow.getHeight()));   // quadratisch
    visRow.removeFromRight (8);
    scope.setBounds (visRow);

    // Unten: die sieben Regler
    area.removeFromTop (10);
    const int knobWidth = area.getWidth() / 7;
    for (auto* knob : { &threshold, &ratio, &knee, &attack, &release, &makeup, &mix })
        knob->setBounds (area.removeFromLeft (knobWidth).reduced (4));
}

void VisualKompressorEditor::timerCallback()
{
    // 1) Neue Pakete vom Audio-Thread abholen (lock-frei)
    float maxInput = 0.0f, maxGr = 0.0f;
    bool  gotData  = false;

    processor.scopeFifo.popAll ([&] (const ScopeFrame& f)
    {
        scope.addFrame (f);
        maxInput = std::max (maxInput, f.inputPeak);
        maxGr    = std::max (maxGr, f.gainReductionDb);
        gotData  = true;
    });

    // 2) Fuer Punkt und GR-Balken etwas beruhigen: schnell hoch, langsam runter
    const float inputDb = gotData ? juce::Decibels::gainToDecibels (maxInput, -120.0f) : -120.0f;
    displayInputDb = std::max (inputDb, displayInputDb - 1.0f);      // faellt mit 60 dB/s
    displayGrDb    = gotData ? maxGr : displayGrDb * 0.85f;          // ohne Audio langsam auf 0

    // 3) Aktuelle Reglerstellungen -> Kurve und Threshold-Linie
    auto param = [this] (const char* id) { return processor.apvts.getRawParameterValue (id)->load(); };
    const float thresholdDb = param ("threshold");

    curve.setParameters (thresholdDb, param ("ratio"), param ("knee"), param ("makeup"));
    curve.setLevel (displayInputDb, displayGrDb);
    scope.setThresholdDb (thresholdDb);
    grMeter.setValueDb (displayGrDb);

    scope.repaint();
    curve.repaint();
}
