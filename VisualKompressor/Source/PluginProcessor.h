#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>

//==============================================================================
// Ein "Bildpunkt" der Wellenform-Anzeige. Der Audio-Thread fasst jeweils
// ein paar hundert Samples zu so einem Paket zusammen und schickt es an die
// Oberflaeche.
//==============================================================================
struct ScopeFrame
{
    float inputPeak  = 0.0f;   // lautester Wert VOR dem Kompressor (linear, 0..1+)
    float outputPeak = 0.0f;   // lautester Wert NACH dem Kompressor (linear)
    float gainReductionDb = 0.0f; // groesste Absenkung in diesem Abschnitt (dB, positiv)
};

//==============================================================================
// Eine Warteschlange zwischen Audio-Thread und Oberflaeche, OHNE Locks und
// OHNE Speicher-Anforderungen im Audio-Thread (der Speicher ist fest
// reserviert). Genau ein Thread schreibt (Audio), genau einer liest (GUI).
//==============================================================================
class ScopeFifo
{
public:
    static constexpr int capacity = 4096;

    // Audio-Thread: Paket ablegen. Ist die Schlange voll (z. B. Fenster zu),
    // wird das Paket einfach verworfen – der Audio-Thread wartet nie.
    void push (const ScopeFrame& frame) noexcept
    {
        const auto scope = fifo.write (1);
        if (scope.blockSize1 > 0)       buffer[(size_t) scope.startIndex1] = frame;
        else if (scope.blockSize2 > 0)  buffer[(size_t) scope.startIndex2] = frame;
    }

    // GUI-Thread: alles abholen, was seit dem letzten Mal angekommen ist.
    template <typename Callback>
    void popAll (Callback&& callback)
    {
        const auto scope = fifo.read (fifo.getNumReady());
        for (int i = 0; i < scope.blockSize1; ++i) callback (buffer[(size_t) (scope.startIndex1 + i)]);
        for (int i = 0; i < scope.blockSize2; ++i) callback (buffer[(size_t) (scope.startIndex2 + i)]);
    }

private:
    juce::AbstractFifo fifo { capacity };
    std::array<ScopeFrame, capacity> buffer {};
};

//==============================================================================
// Der "Audio-Teil" des Plugins: hier passiert die eigentliche Kompression.
//==============================================================================
class VisualKompressorProcessor : public juce::AudioProcessor
{
public:
    VisualKompressorProcessor();
    ~VisualKompressorProcessor() override = default;

    // --- Audio ---------------------------------------------------------------
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    // --- Editor (Oberflaeche) -------------------------------------------------
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    // --- Allgemeines ----------------------------------------------------------
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    // --- Presets / Programme (brauchen wir nicht) ------------------------------
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    // --- Speichern / Laden (FL Studio speichert damit die Reglerstellungen) ---
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==========================================================================
    // Alle Parameter (Regler) des Plugins leben hier drin.
    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    // Statische Kennlinie: wie viel dB Reduktion bei welchem Eingangspegel?
    // "static", damit die Oberflaeche mit exakt derselben Formel die Kurve zeichnet.
    static float computeGainReductionDb (float inputDb, float thresholdDb,
                                         float ratio, float kneeDb) noexcept;

    // --- Daten fuer die Anzeigen (Audio-Thread schreibt, GUI liest) -----------
    // Alles laeuft ueber diese eine lock-freie Warteschlange: Wellenform,
    // GR-Verlauf, GR-Balken und der Punkt auf der Kurve.
    ScopeFifo scopeFifo;

    // So viel Zeit zeigt die Wellenform an (Sekunden) bei dieser Spaltenzahl:
    static constexpr double scopeSeconds = 4.0;
    static constexpr int    scopeColumns = 600;

private:
    double sampleRate = 44100.0;
    float  envelopeDb = 0.0f;   // geglaettete Gain Reduction (Attack/Release)

    // Sammelt Samples, bis ein ScopeFrame voll ist
    int        samplesPerFrame   = 294;
    int        samplesInFrame    = 0;
    ScopeFrame pendingFrame;

    // Zeiger auf die Parameterwerte (schneller Zugriff im Audio-Thread)
    std::atomic<float>* thresholdParam = nullptr;
    std::atomic<float>* ratioParam     = nullptr;
    std::atomic<float>* kneeParam      = nullptr;
    std::atomic<float>* attackParam    = nullptr;
    std::atomic<float>* releaseParam   = nullptr;
    std::atomic<float>* makeupParam    = nullptr;
    std::atomic<float>* mixParam       = nullptr;

    // Weiche Uebergaenge, damit Reglerbewegungen nicht knacksen
    juce::SmoothedValue<float> makeupGainSmoothed, mixSmoothed;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VisualKompressorProcessor)
};
