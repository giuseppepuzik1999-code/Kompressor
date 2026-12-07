#include "PluginEditor.h"

//==============================================================================
KompressorLookAndFeel::KompressorLookAndFeel()
{
    setColour (juce::PopupMenu::backgroundColourId,            Colours::panel);
    setColour (juce::PopupMenu::textColourId,                  Colours::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, Colours::accent.withAlpha (0.35f));
    setColour (juce::PopupMenu::highlightedTextColourId,       Colours::text);
}

void KompressorLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                              float sliderPos, float startAngle, float endAngle, juce::Slider&)
{
    const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (4.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto  centre = bounds.getCentre();
    const float angle  = startAngle + sliderPos * (endAngle - startAngle);

    // 1) Skalenstriche rund um den Knopf (wie auf einer Frontplatte)
    const float tickInner = radius * 0.86f, tickOuter = radius;
    for (int i = 0; i <= 10; ++i)
    {
        const float a = startAngle + (endAngle - startAngle) * (float) i / 10.0f;
        const auto dir = juce::Point<float> (std::sin (a), -std::cos (a));
        g.setColour (a <= angle + 0.001f ? Colours::accent : Colours::grid.brighter (0.6f));
        g.drawLine ({ centre + dir * tickInner, centre + dir * tickOuter }, i % 5 == 0 ? 2.0f : 1.2f);
    }

    // 2) Der Knopf selbst: dunkler Metall-Look mit Verlauf und Rand
    const float knobR = radius * 0.72f;
    const auto knob = juce::Rectangle<float> (knobR * 2.0f, knobR * 2.0f).withCentre (centre);

    g.setColour (juce::Colours::black.withAlpha (0.6f));                       // Schatten
    g.fillEllipse (knob.translated (0.0f, 2.0f).expanded (1.0f));

    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a4e57), knob.getX(), knob.getY(),
                                             juce::Colour (0xff16181c), knob.getRight(), knob.getBottom(), false));
    g.fillEllipse (knob);

    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2c2f35), centre.x, knob.getY(),
                                             juce::Colour (0xff1c1e22), centre.x, knob.getBottom(), false));
    g.fillEllipse (knob.reduced (knobR * 0.12f));                              // Kappe

    g.setColour (juce::Colour (0xff5a5f69));
    g.drawEllipse (knob, 1.2f);

    // 3) Zeiger: weisse Linie von innen zum Rand der Kappe
    const auto dir = juce::Point<float> (std::sin (angle), -std::cos (angle));
    g.setColour (Colours::text);
    g.drawLine ({ centre + dir * (knobR * 0.25f), centre + dir * (knobR * 0.85f) }, 3.0f);
}

void KompressorLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool,
                                          int, int, int, int, juce::ComboBox& box)
{
    const auto area = juce::Rectangle<int> (0, 0, width, height).toFloat();
    g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
    g.fillRect (area);
    g.setColour (box.findColour (juce::ComboBox::outlineColourId));
    g.drawRect (area, 1.0f);

    // Pfeil rechts
    const auto arrow = juce::Rectangle<float> ((float) width - 22.0f, (float) height * 0.5f - 3.0f, 10.0f, 6.0f);
    juce::Path p;
    p.addTriangle (arrow.getX(), arrow.getY(), arrow.getRight(), arrow.getY(), arrow.getCentreX(), arrow.getBottom());
    g.setColour (box.findColour (juce::ComboBox::arrowColourId));
    g.fillPath (p);
}

void KompressorLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int width, int height)
{
    g.fillAll (findColour (juce::PopupMenu::backgroundColourId));
    g.setColour (Colours::accent.withAlpha (0.6f));
    g.drawRect (0, 0, width, height, 1);
}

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
      shapeEditor (p.apvts),
      threshold (p.apvts, "threshold", "Threshold"),
      ratio     (p.apvts, "ratio",     "Ratio"),
      knee      (p.apvts, "knee",      "Knee"),
      attack    (p.apvts, "attack",    "Attack"),
      release   (p.apvts, "release",   "Release"),
      makeup    (p.apvts, "makeup",    "Makeup"),
      mix       (p.apvts, "mix",       "Mix")
{
    setLookAndFeel (&lookAndFeel);   // gilt fuer alle Kinder (Regler, Auswahl)
    addAndMakeVisible (scope);
    addAndMakeVisible (curve);
    addAndMakeVisible (grMeter);
    addAndMakeVisible (shapeEditor);

    for (auto* knob : { &threshold, &ratio, &knee, &attack, &release, &makeup, &mix })
        addAndMakeVisible (knob);

    // --- Typ-Auswahl ---------------------------------------------------------
    typeLabel.setText ("Typ", juce::dontSendNotification);
    typeLabel.setColour (juce::Label::textColourId, Colours::dimText);
    typeLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (typeLabel);

    typeBox.addItemList (VisualKompressorProcessor::getTypeNames(), 1);   // IDs 1..6
    typeBox.setColour (juce::ComboBox::backgroundColourId, Colours::panel);
    typeBox.setColour (juce::ComboBox::textColourId,       Colours::text);
    typeBox.setColour (juce::ComboBox::outlineColourId,    Colours::accent.withAlpha (0.6f));
    typeBox.setColour (juce::ComboBox::arrowColourId,      Colours::accent);
    addAndMakeVisible (typeBox);
    typeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, "type", typeBox);
    typeBox.onChange = [this] { updateTypeInfo(); };

    typeInfo.setColour (juce::Label::textColourId, Colours::dimText);
    typeInfo.setFont (juce::FontOptions (12.5f));
    addAndMakeVisible (typeInfo);
    updateTypeInfo();

    setSize (980, 520);
    startTimerHz (60);   // Anzeigen 60x pro Sekunde aktualisieren
}

VisualKompressorEditor::~VisualKompressorEditor()
{
    setLookAndFeel (nullptr);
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

void VisualKompressorEditor::updateTypeInfo()
{
    // Texte als UTF-8 (\xc3\xa4 = ä usw.), damit Umlaute auf jedem System stimmen
    static const char* const infos[] = {
        "Sauber und neutral, macht genau, was die Regler sagen",
        "Misst die Lautheit (RMS): gleichm\xc3\xa4\xc3\x9fig, pr\xc3\xa4zise, gut als Bus-Kleber",
        "Sehr schnell, hartes Knie, aggressiv mit Biss (1176-Stil)",
        "Weich, Attack mind. 10 ms, Release passt sich an (LA-2A-Stil)",
        "Ratio w\xc3\xa4" "chst mit dem Pegel, warme R\xc3\xb6hren-Obert\xc3\xb6ne",
        "R\xc3\xbc" "ckkopplung, Opto-Release, Band-W\xc3\xa4rme, weiche H\xc3\xb6hen"
    };
    const int index = juce::jlimit (0, VisualKompressorProcessor::numTypes - 1, typeBox.getSelectedItemIndex());
    typeInfo.setText (juce::String::fromUTF8 (infos[index]), juce::dontSendNotification);
}

void VisualKompressorEditor::resized()
{
    // Kopfzeile: Typ-Auswahl in der Mitte
    auto header = getLocalBounds().removeFromTop (44).reduced (16, 8);
    header.removeFromLeft (230);                    // Platz fuer den Titel
    header.removeFromRight (90);                    // "Bebe Audio"
    typeLabel.setBounds (header.removeFromLeft (36));
    header.removeFromLeft (6);
    typeBox.setBounds (header.removeFromLeft (170));
    header.removeFromLeft (10);
    typeInfo.setBounds (header);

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
    shapeEditor.setBounds (area.removeFromRight (290).withTrimmedTop (6).withTrimmedBottom (4));
    area.removeFromRight (8);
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

    const int type = (int) param ("type");
    curve.setParameters (thresholdDb, param ("ratio"),
                         VisualKompressorProcessor::effectiveKneeDb (type, param ("knee")), param ("makeup"));
    curve.setLevel (displayInputDb, displayGrDb);
    scope.setThresholdDb (thresholdDb);
    grMeter.setValueDb (displayGrDb);

    scope.repaint();
    curve.repaint();
}
