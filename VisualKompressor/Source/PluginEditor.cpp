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
                                              float sliderPos, float startAngle, float endAngle, juce::Slider& slider)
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
        g.setColour (a <= angle + 0.001f ? slider.findColour (juce::Slider::rotarySliderFillColourId)
                                         : Colours::grid.brighter (0.6f));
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

void KompressorLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour&,
                                                  bool isMouseOver, bool isDown)
{
    const auto area = button.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = button.getToggleState();
    auto fill = on ? button.findColour (juce::TextButton::buttonOnColourId) : Colours::panel;
    if (isMouseOver) fill = fill.brighter (0.15f);
    if (isDown)      fill = fill.darker (0.2f);
    g.setColour (fill);
    g.fillRect (area);
    g.setColour (on ? fill.brighter (0.3f) : Colours::grid.brighter (0.6f));
    g.drawRect (area, 1.0f);
}

//==============================================================================
LabeledKnob::LabeledKnob (juce::AudioProcessorValueTreeState& apvts,
                          const juce::String& paramId, const juce::String& labelText)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 74, 20);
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

void LabeledKnob::setAccentColour (juce::Colour c)
{
    slider.setColour (juce::Slider::rotarySliderFillColourId, c);
    label.setColour (juce::Label::textColourId, c);
}

void LabeledKnob::resized()
{
    auto area = getLocalBounds();
    label.setBounds (area.removeFromTop (20));
    slider.setBounds (area);
}

//==============================================================================
TypeSelector::TypeSelector (juce::AudioProcessorValueTreeState& apvts)
    : names (VisualKompressorProcessor::getTypeNames())
{
    attachment = std::make_unique<juce::ParameterAttachment> (*apvts.getParameter ("type"), [this] (float v)
    {
        index = juce::jlimit (0, names.size() - 1, juce::roundToInt (v));
        repaint();
        if (onChange) onChange();
    });
    attachment->sendInitialUpdate();
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void TypeSelector::step (int delta)
{
    const int n = names.size();
    attachment->setValueAsCompleteGesture ((float) (((index + delta) % n + n) % n));
}

void TypeSelector::mouseDown (const juce::MouseEvent& e)
{
    step (e.position.x < (float) getWidth() * 0.33f ? -1 : 1);
}

void TypeSelector::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    // Kleine Bewegungen (Touchpad) sammeln, damit nicht jeder Hauch weiterschaltet
    wheelAccumulator += wheel.deltaY;
    if (std::abs (wheelAccumulator) >= 0.12f)
    {
        step (wheelAccumulator > 0.0f ? -1 : 1);   // Rad hoch = vorheriger, runter = naechster
        wheelAccumulator = 0.0f;
    }
}

void TypeSelector::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (Colours::panel);
    g.fillRect (area);
    g.setColour (Colours::accent.withAlpha (0.7f));
    g.drawRect (area, 1.0f);

    // Pfeile links/rechts
    auto drawArrow = [&] (juce::Rectangle<float> r, bool left)
    {
        const auto c = r.getCentre();
        juce::Path p;
        if (left) p.addTriangle (c.x + 4.0f, c.y - 6.0f, c.x + 4.0f, c.y + 6.0f, c.x - 4.0f, c.y);
        else      p.addTriangle (c.x - 4.0f, c.y - 6.0f, c.x - 4.0f, c.y + 6.0f, c.x + 4.0f, c.y);
        g.setColour (Colours::accent);
        g.fillPath (p);
    };
    auto inner = area.reduced (1.0f);
    drawArrow (inner.removeFromLeft (26.0f), true);
    drawArrow (inner.removeFromRight (26.0f), false);

    // Name
    auto textArea = inner.withTrimmedBottom (7.0f);
    g.setColour (Colours::text);
    g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    g.drawText (names[index], textArea, juce::Justification::centred);

    // Positions-Punkte (quadratisch, passend zum eckigen Design)
    const float dot = 4.0f, gap = 4.0f;
    const float totalW = (float) names.size() * dot + (float) (names.size() - 1) * gap;
    float x = inner.getCentreX() - totalW * 0.5f;
    for (int i = 0; i < names.size(); ++i, x += dot + gap)
    {
        g.setColour (i == index ? Colours::accent : Colours::grid.brighter (0.5f));
        g.fillRect (x, inner.getBottom() - 7.0f, dot, dot);
    }
}

//==============================================================================
VisualKompressorEditor::VisualKompressorEditor (VisualKompressorProcessor& p)
    : AudioProcessorEditor (&p), processor (p),
      scope (p.apvts),
      shapeEditor (p.apvts),
      threshold (p.apvts, "threshold", "Threshold"),
      ratio     (p.apvts, "ratio",     "Ratio"),
      knee      (p.apvts, "knee",      "Knee"),
      attack    (p.apvts, "attack",    "Attack"),
      release   (p.apvts, "release",   "Release"),
      makeup    (p.apvts, "makeup",    "Makeup"),
      mix       (p.apvts, "mix",       "Mix"),
      protect   (p.apvts, "protect",   "Protect"),
      protectNote (p.apvts, "protectNote", "Protect"),
      typeSelector (p.apvts)
{
    setLookAndFeel (&lookAndFeel);   // gilt fuer alle Kinder (Regler, Auswahl)
    addAndMakeVisible (scope);
    addAndMakeVisible (curve);
    addAndMakeVisible (grMeter);
    addAndMakeVisible (shapeEditor);

    for (auto* knob : { &threshold, &ratio, &knee, &attack, &release, &protect, &makeup, &mix })
        addAndMakeVisible (knob);

    // --- Typ-Auswahl ---------------------------------------------------------
    typeLabel.setText ("Typ", juce::dontSendNotification);
    typeLabel.setColour (juce::Label::textColourId, Colours::dimText);
    typeLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (typeLabel);

    typeSelector.onChange = [this] { updateTypeInfo(); };
    addAndMakeVisible (typeSelector);

    // Zeit-Regler in den Farben der GR-Anzeige
    attack.setAccentColour  (Colours::attack);
    release.setAccentColour (Colours::release);
    protect.setAccentColour (Colours::protect);
    protectNote.setAccentColour (Colours::protect);
    addChildComponent (protectNote);

    // SYNC-Schalter
    protectSyncButton.setClickingTogglesState (true);
    protectSyncButton.setColour (juce::TextButton::buttonOnColourId, Colours::protect);
    protectSyncButton.setColour (juce::TextButton::textColourOffId,  Colours::dimText);
    protectSyncButton.setColour (juce::TextButton::textColourOnId,   juce::Colours::white);
    protectSyncButton.setTooltip ("Protect im Songtempo (Notenwert statt ms)");
    addAndMakeVisible (protectSyncButton);
    protectSyncAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "protectSync", protectSyncButton);
    protectSyncButton.onStateChange = [this] { updateProtectSyncView(); };
    updateProtectSyncView();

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

    // Regler-Gruppen: eckiger Rahmen mit Ueberschrift
    auto drawGroup = [&] (juce::Rectangle<int> r, const juce::String& title)
    {
        if (r.isEmpty()) return;
        g.setColour (Colours::grid.brighter (0.3f));
        g.drawRect (r.withTrimmedTop (7), 1);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        const int w = (int) juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), title) + 12;
        auto titleBox = juce::Rectangle<int> (r.getX() + 8, r.getY(), w, 14);
        g.setColour (Colours::background);
        g.fillRect (titleBox);
        g.setColour (Colours::dimText);
        g.drawText (title, titleBox, juce::Justification::centred);
    };
    drawGroup (groupLevel,  "PEGEL");
    drawGroup (groupTime,   "ZEIT");
    drawGroup (groupOutput, "AUSGANG");
}

void VisualKompressorEditor::updateProtectSyncView()
{
    const bool sync = protectSyncButton.getToggleState();
    protect.setVisible (! sync);
    protectNote.setVisible (sync);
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
    const int index = juce::jlimit (0, VisualKompressorProcessor::numTypes - 1, typeSelector.getIndex());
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
    typeSelector.setBounds (header.removeFromLeft (190));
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

    // Unten: Regler in drei Gruppen + Kurven-Editor
    area.removeFromTop (8);
    shapeEditor.setBounds (area.removeFromRight (290).withTrimmedTop (6).withTrimmedBottom (2));
    area.removeFromRight (10);

    const int gap = 10;
    const int knobWidth = (area.getWidth() - 2 * gap) / 8;
    auto layoutGroup = [&] (juce::Rectangle<int>& groupRect, std::initializer_list<LabeledKnob*> knobs)
    {
        groupRect = area.removeFromLeft (knobWidth * (int) knobs.size());
        auto inner = groupRect.withTrimmedTop (16);   // Platz fuer die Gruppen-Ueberschrift
        for (auto* knob : knobs)
            knob->setBounds (inner.removeFromLeft (knobWidth).reduced (2, 0));
        area.removeFromLeft (gap);
    };
    layoutGroup (groupLevel,  { &threshold, &ratio, &knee });
    layoutGroup (groupTime,   { &attack, &release, &protect });
    protectNote.setBounds (protect.getBounds());
    // SYNC-Schalter rechts in der Ueberschrift der ZEIT-Gruppe
    protectSyncButton.setBounds (groupTime.getRight() - 50, groupTime.getY() - 1, 42, 15);
    layoutGroup (groupOutput, { &makeup, &mix });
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
    // Punkt auf der Kurve: Wir suchen den Eingangspegel, bei dem die Kennlinie genau
    // die Absenkung ergibt, die der Kompressor GERADE macht. So sitzt der Punkt immer
    // auf der Linie und zeigt trotzdem Attack/Release: beim Zupacken laeuft er die
    // Kurve hoch, beim Loslassen langsam wieder herunter.
    {
        const float ratioNow = param ("ratio");
        const float kneeNow  = VisualKompressorProcessor::effectiveKneeDb (type, param ("knee"));
        float pointInputDb;
        if (displayGrDb > 0.05f)
            pointInputDb = VisualKompressorProcessor::inputForGainReductionDb (displayGrDb, thresholdDb, ratioNow, kneeNow);
        else
            pointInputDb = std::min (displayInputDb, thresholdDb - kneeNow * 0.5f);   // unter dem Threshold: echter Pegel

        curve.setLevel (pointInputDb,
                        VisualKompressorProcessor::computeGainReductionDb (pointInputDb, thresholdDb, ratioNow, kneeNow));
    }
    scope.setThresholdDb (thresholdDb);
    grMeter.setValueDb (displayGrDb);

    scope.repaint();
    curve.repaint();
}
