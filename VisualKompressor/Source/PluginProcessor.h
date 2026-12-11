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
    float grChangeDb      = 0.0f; // wie sich die Absenkung in diesem Abschnitt veraendert hat:
                                  // > 0 = Kompressor packt zu (Attack), < 0 = laesst los (Release)
    bool  hitTrigger      = false;  // in diesem Abschnitt wurde ein Schlag erkannt (Protect startet)
    bool  protectActive   = false;  // Protect-Zeit lief
    signed char grTurn    = 0;      // +1 = GR-Kurve beginnt zu steigen (Attack, Tal liegt davor),
                                    // -1 = Attack vorbei (Gipfel oder Plateau liegt davor)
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
// Die Kompressor-Arten (Typ-Auswahl oben im Fenster). Die Reihenfolge darf
// sich NIE aendern, sonst laden alte FL-Studio-Projekte den falschen Typ.
// Neue Typen immer nur hinten anhaengen.
//==============================================================================
enum class KompressorType : int
{
    clean = 0,   // sauber/digital (so klang das Plugin bisher)
    vca,         // VCA: RMS-Messung, praezise, "Bus-Kleber"
    fet,         // FET: Rueckkopplung, sehr schnell, aggressiv, ungerade Obertoene
    opto,        // Opto: weich, programmabhaengiges Release in zwei Stufen
    tube,        // Roehre / Vari-Mu: Ratio waechst mit dem Pegel, warme gerade Obertoene
    vintage      // Vintage: Rueckkopplung, zweistufiges Release, Band-/Trafo-Waerme, sanfte Hoehen
};

// So "klingt" ein Typ: Messung, Zeitverhalten, Knie und Faerbung.
struct KompressorCharacter
{
    bool  feedback      = false;  // Pegel hinter dem Kompressor messen (wie FET/Vintage-Geraete)
    bool  rmsDetector   = false;  // Durchschnittspegel (RMS) statt Spitzenpegel messen
    bool  twoStageRelease = false;// erst schnell, dann langsam loslassen (Opto-Zelle)
    float attackScale   = 1.0f;   // Attack-Regler wird damit multipliziert
    float attackMinMs   = 0.0f;   // schneller als das geht dieser Typ nicht
    float releaseScale  = 1.0f;   // Release-Regler wird damit multipliziert
    float kneeAddDb     = 0.0f;   // zusaetzliches Knie (dB)
    float kneeScale     = 1.0f;   // Knie-Regler wird damit multipliziert
    float drive         = 1.0f;   // wie stark die Saettigung angefahren wird
    float bias          = 0.0f;   // > 0 = unsymmetrisch = gerade Obertoene (Roehre)
    float saturation    = 0.0f;   // 0 = keine Faerbung, 1 = volle Saettigung
    float lowpassHz     = 0.0f;   // > 0 = Hoehen sanft abrunden (Band/Trafo)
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

    // Umkehrung der Kennlinie: bei welchem Eingangspegel ergibt sich genau diese
    // Absenkung? (Fuer den Punkt auf der Kurve in der Anzeige.)
    static float inputForGainReductionDb (float gainReductionDb, float thresholdDb,
                                          float ratio, float kneeDb) noexcept
    {
        if (ratio <= 1.0f) return thresholdDb;   // 1:1 komprimiert nie
        float lo = thresholdDb - kneeDb * 0.5f, hi = 60.0f;
        for (int i = 0; i < 40; ++i)             // Intervallhalbierung, die Kennlinie steigt monoton
        {
            const float mid = 0.5f * (lo + hi);
            if (computeGainReductionDb (mid, thresholdDb, ratio, kneeDb) < gainReductionDb) lo = mid; else hi = mid;
        }
        return 0.5f * (lo + hi);
    }

    // Protect im Tempo-Sync: Notenwerte und ihre Laenge in Viertelnoten
    static juce::StringArray getProtectNoteNames()
    {
        return { "1/64", "1/32", "1/16T", "1/16", "1/16.", "1/8T", "1/8", "1/8.",
                 "1/4T", "1/4", "1/4.", "1/2T", "1/2", "1/2.", "1 Takt", "2 Takte" };
    }
    static double protectNoteQuarters (int index) noexcept
    {
        static const double q[] = { 1.0 / 16, 1.0 / 8, 1.0 / 6, 1.0 / 4, 3.0 / 8, 1.0 / 3, 1.0 / 2, 3.0 / 4,
                                    2.0 / 3, 1.0, 1.5, 4.0 / 3, 2.0, 3.0, 4.0, 8.0 };
        return q[juce::jlimit (0, 15, index)];
    }
    static constexpr int defaultProtectNote = 9;   // 1/4

    // Die Namen in der Typ-Auswahl und die Eigenschaften jedes Typs
    static juce::StringArray getTypeNames();
    static constexpr int numTypes = 6;
    static KompressorCharacter getCharacter (int typeIndex) noexcept;

    // --- Form der Attack-/Release-Kurve ---------------------------------------
    // Regler "A-Kurve"/"R-Kurve": -100 … +100 %, 0 = klassisch exponentiell (wie bisher).
    //  > 0: bauchiger  = schnell am Anfang, lange sanfte Annaeherung am Ende
    //  < 0: gestreckter = langsamer Anfang, packt/laesst am Ende schlagartig
    // Intern: Exponent n der Gleichung  Geschwindigkeit ~ (Restweg)^n
    static float shapeExponent (float shapePercent) noexcept
    {
        const float v = juce::jlimit (-100.0f, 100.0f, shapePercent) / 100.0f;
        return v >= 0.0f ? 1.0f + v : 1.0f + 2.0f * v;   // 2 … 1 … -1
    }

    // Damit der Attack-/Release-Regler bei jeder Form ungefaehr dieselbe Zeit
    // meint: alle Formen erreichen 90 % des Weges gleichzeitig.
    static float shapeRateScale (float n) noexcept
    {
        const float ln10 = 2.302585f;
        if (std::abs (n - 1.0f) < 1.0e-3f) return 1.0f;
        return (1.0f - std::pow (0.1f, 1.0f - n)) / (1.0f - n) / ln10;
    }

    // Ein Schritt der Huellkurve: welcher Anteil des Restwegs in diesem Sample?
    // rate = 1 - Koeffizient (wie beim klassischen 1-Pol-Glaetter).
    // Der Restweg wird auf den Weg zu Beginn der Bewegung (referenceDb) bezogen. So dauert
    // ein Attack/Release mit Kurvenform gleich lang, egal ob 3 dB oder 25 dB abgesenkt wird.
    static float shapedFraction (float distanceDb, float referenceDb, float rate, float n, float rateScale) noexcept
    {
        const float q = juce::jmax (1.0e-4f, std::abs (distanceDb) / juce::jmax (1.0e-3f, referenceDb));
        return juce::jmin (1.0f, rate * rateScale * std::pow (q, n - 1.0f));
    }

    // Wie breit das Knie bei diesem Typ wirklich ist (Audio UND Kurve nutzen das)
    static float effectiveKneeDb (int typeIndex, float kneeDb) noexcept;

    // Ab wie viel dB Umkehr eine GR-Kurve von "steigt" auf "faellt" wechselt (und umgekehrt).
    // Gemeinsam fuer Schlag-Erkennung (Audio) und Attack/Release-Farben (Anzeige).
    static float turnHysteresisDb (float grDb) noexcept   { return 0.2f + 0.08f * grDb; }
    // Steigt die GR-Kurve so viele Spalten (0.1 s) lang nicht mehr nennenswert, ist der
    // Attack vorbei (Plateau, z. B. Dauerton). Ein weiterer Anstieg ist dann ein neuer Schlag.
    static constexpr int grStallColumns = 15;
    static bool grProgress (float g, float refDb) noexcept { return g > refDb + 0.3f * turnHysteresisDb (refDb); }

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
    float  slowEnvelopeDb = 0.0f; // langsamer Teil fuer zweistufiges Release (Opto/Vintage)
    float  rmsState   = 0.0f;   // gleitender Mittelwert von x^2 fuer den RMS-Detektor
    float  feedbackLevelDb = -120.0f; // Ausgangspegel vom letzten Sample (Rueckkopplung)
    int    lastType   = 0;

    // Protect: Schlag-Erkennung und Sperrzeit
    int    protectSamples     = 0;
    int    protectSamplesLeft = 0;
    int    samplesSinceHit    = 1 << 30;
    int    hitCaptureSamples  = 0;
    int    hitRiseSamples     = 0;
    bool   grRising           = false;   // GR-Kurve steigt gerade (Attack)
    float  grExtremeDb        = 0.0f;    // letzter Gipfel bzw. letztes Tal der GR-Kurve
    float  grStallRefDb       = 0.0f;    // Plateau-Erkennung waehrend eines Anstiegs
    int    grStallCount       = 0;
    int    detectorHoldSamples = 480;
    float  detectorDecayCoeff  = 0.99f;
    float  holdPeak (float x, float& held, int& holdLeft) const noexcept;
    float  shapeRefDb         = 0.0f;    // Weg zu Beginn der aktuellen Attack-/Release-Bewegung
    bool   envAttacking       = false;
    float  detectorHeld       = 0.0f;    // Spitzenwert-Halter vor der Kennlinie (siehe processBlock)
    int    detectorHoldLeft   = 0;
    float  feedbackHeld       = 0.0f;
    int    feedbackHoldLeft   = 0;
    std::array<float, 4> grHold {};       // letzte GR-Spalten fuer die Schlag-Erkennung
    int    grHoldPos          = 0;
    float  hitCapDb           = 0.0f;

    // Pro Kanal: DC-Filter nach der Saettigung und Tiefpass fuer Vintage
    std::array<float, 2> dcX1 {}, dcY1 {}, lowpassState {};
    float dcCoeff = 0.9995f, rmsCoeff = 0.999f, slowAttackCoeff = 0.9999f;

    void resetCharacterState() noexcept;

    // Sammelt Samples, bis ein ScopeFrame voll ist
    int        samplesPerFrame   = 294;
    int        samplesInFrame    = 0;
    ScopeFrame pendingFrame;
    float      frameStartReductionDb = 0.0f;   // Absenkung zu Beginn der aktuellen Spalte

    // Zeiger auf die Parameterwerte (schneller Zugriff im Audio-Thread)
    std::atomic<float>* thresholdParam = nullptr;
    std::atomic<float>* ratioParam     = nullptr;
    std::atomic<float>* kneeParam      = nullptr;
    std::atomic<float>* attackParam    = nullptr;
    std::atomic<float>* releaseParam   = nullptr;
    std::atomic<float>* makeupParam    = nullptr;
    std::atomic<float>* mixParam       = nullptr;
    std::atomic<float>* typeParam      = nullptr;
    std::atomic<float>* attackShapeParam  = nullptr;
    std::atomic<float>* releaseShapeParam = nullptr;
    std::atomic<float>* protectParam      = nullptr;
    std::atomic<float>* protectSyncParam  = nullptr;
    std::atomic<float>* protectNoteParam  = nullptr;
    double hostBpm = 120.0;   // Tempo vom Host (FL Studio), 120 wenn unbekannt

    // Weiche Uebergaenge, damit Reglerbewegungen nicht knacksen
    juce::SmoothedValue<float> makeupGainSmoothed, mixSmoothed;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VisualKompressorProcessor)
};
