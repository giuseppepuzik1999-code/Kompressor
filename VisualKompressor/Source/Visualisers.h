#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include <vector>
#include <array>

//==============================================================================
// Farben, die ueberall in der Oberflaeche benutzt werden.
//==============================================================================
namespace Colours
{
    const juce::Colour background { 0xff000000 };   // schwarz
    const juce::Colour panel      { 0xff0e0f12 };
    const juce::Colour grid       { 0xff262930 };
    const juce::Colour input      { 0xff6f7d95 };   // Signal vor dem Kompressor (grau-blau)
    const juce::Colour accent     { 0xffff8a3d };   // Signal nach dem Kompressor (orange)
    const juce::Colour reduction  { 0xffff4d6d };   // Gain Reduction (rot)
    const juce::Colour threshold  { 0xfff5d76e };   // Threshold-Linie (gelb)
    const juce::Colour attack     { 0xff0a7cff };   // Attack-Phase: Kompressor packt zu (sattes Blau)
    const juce::Colour hit        { 0xffffe600 };   // Schlag erkannt (gelb)
    const juce::Colour protect    { 0xffff1493 };   // Protect/Hold-Sperrzeit (knallig pink)
    const juce::Colour release    { 0xff12d65a };   // Release-Phase: Kompressor laesst los (sattes Gruen)
    const juce::Colour text       { 0xffe6e6e6 };
    const juce::Colour dimText    { 0xff9aa0aa };
}

//==============================================================================
// Laufende Wellenform: Eingang (grau) und Ausgang (orange) uebereinander,
// dazu von oben die Gain Reduction als rote Flaeche und die Threshold-Linie.
// Hoehe in dB (nicht linear), damit man die Kompression gut sieht.
//==============================================================================
class WaveformScope : public juce::Component
{
public:
    explicit WaveformScope (juce::AudioProcessorValueTreeState& apvts);

    // Legende: Klick auf Attack/Release/Protect/Peak/Schlag schaltet die Anzeige an/aus
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;

    // Welche Markierungen gezeigt werden (gespeichert im Projekt, kein Automations-Parameter)
    enum Layer { layerAttack = 0, layerRelease, layerProtect, layerPeak, layerHit, numLayers };
    bool isLayerVisible (Layer) const;
    void toggleLayer (Layer);

    void addFrame (const ScopeFrame& frame);   // neue Spalte rechts anhaengen
    void setThresholdDb (float newThresholdDb);
    void paint (juce::Graphics&) override;

    static constexpr float minDb = -60.0f;     // unterster angezeigter Pegel
    static constexpr float maxGrDb = 24.0f;    // GR-Skala von oben (0 … 24 dB)

private:
    std::vector<ScopeFrame> history;           // Ringpuffer, nur im GUI-Thread benutzt
    std::vector<int>        phases;            // Attack/Release pro Spalte (beim Zeichnen berechnet)

    juce::AudioProcessorValueTreeState& apvts;
    std::array<juce::Rectangle<float>, numLayers> legendHitAreas;   // klickbare Legenden-Eintraege
    int legendLayerAt (juce::Point<float>) const;
    int   writeIndex  = 0;
    float thresholdDb = -18.0f;
};

//==============================================================================
// Kompressorkurve (Kennlinie): x = Eingangspegel, y = Ausgangspegel.
// Aendert sich live mit Threshold/Ratio/Knee/Makeup. Der Punkt zeigt, wo
// das Signal gerade liegt, die rote Linie darunter, wie viel abgesenkt wird.
//==============================================================================
class TransferCurve : public juce::Component
{
public:
    TransferCurve() { for (auto& t : trail) t = { -120.0f, -120.0f }; }
    void setParameters (float thresholdDb, float ratio, float kneeDb, float makeupDb);
    void setLevel (float inputDb, float gainReductionDb);
    void paint (juce::Graphics&) override;

    static constexpr float minDb = -60.0f;
    static constexpr float maxDb = 6.0f;

private:
    juce::Point<float> dbToPoint (juce::Rectangle<float> area, float inDb, float outDb) const;

    float thresholdDb = -18.0f, ratio = 4.0f, kneeDb = 6.0f, makeupDb = 0.0f;
    float inputDb = -120.0f, gainReductionDb = 0.0f;

    // Kleine Spur hinter dem Punkt (letzte Positionen)
    static constexpr int trailLength = 24;
    juce::Point<float> trail[trailLength];   // (inDb, outDb)
    int trailIndex = 0;
};

//==============================================================================
// Senkrechte Anzeige fuer die Gain Reduction (wie viel der Kompressor gerade absenkt).
//==============================================================================
struct GainReductionMeter : public juce::Component
{
    void paint (juce::Graphics&) override;
    void setValueDb (float newDb);

    float valueDb   = 0.0f;
    static constexpr float maxDb = 24.0f;
};

//==============================================================================
// Editor fuer die Form der Attack- und Release-Kurve. Links Attack (blau),
// rechts Release (gruen). Mit der Maus ziehen: die Kurve folgt der Maus (bauchiger
// oder gestreckter, Doppelklick = zurueck auf Standard.
//==============================================================================
class EnvelopeShapeEditor : public juce::Component
{
public:
    EnvelopeShapeEditor (juce::AudioProcessorValueTreeState& apvts);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    struct Side
    {
        juce::String name;
        juce::Colour colour;
        bool isAttack;
        float value = 0.0f;                                 // -100 … +100
        std::unique_ptr<juce::ParameterAttachment> attachment;
    };

    Side attackSide, releaseSide;
    Side* dragging = nullptr;
    float dragStartValue = 0.0f;

    juce::Rectangle<float> sideArea (const Side&) const;
    Side& sideAt (juce::Point<float>);
    void paintSide (juce::Graphics&, const Side&);
};
