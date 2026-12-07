# Kompressor – Bebe Audio

Hier liegen die VST3-Plugins von **Bebe Audio** für FL Studio (und andere DAWs),
gebaut mit [JUCE](https://juce.com) 8.0.9 und CMake.

| Ordner | Plugin | Beschreibung |
|---|---|---|
| [`VisualKompressor/`](VisualKompressor/) | **Visual Kompressor** | Kompressor mit 6 Typen (Clean, VCA, FET, Opto, Röhre, Vintage), Live-Wellenform, Gain-Reduction-Anzeige und Kompressorkurve |

![Visual Kompressor](VisualKompressor/screenshot.png)

## Wie komme ich an die Dateien und wie teste ich?

👉 **Lies die [ANLEITUNG.md](ANLEITUNG.md).** Dort steht Schritt für Schritt erklärt:

1. was Git und GitHub überhaupt sind,
2. wie du dir dieses Repo auf deinen PC holst (und später Updates),
3. wie du das Plugin unter Windows baust und in FL Studio lädst,
4. wie du es auf macOS und Linux testest.

## Kurzfassung (Windows, für wenn du es schon mal gemacht hast)

**FL Studio schließen**, dann im Repo-Ordner doppelt auf **`Update-VisualKompressor.bat`** klicken
und bei der Windows-Frage „Ja“ sagen. Die Datei holt die neueste Version, baut und installiert.

Oder von Hand:

In der **Developer PowerShell for VS, als Administrator**:

```powershell
cd C:\Dev\Kompressor
git pull
cd VisualKompressor
cmake -B build -A x64
cmake --build build --config Release
```

Das Plugin landet automatisch in `C:\Program Files\Common Files\VST3`.
Danach in FL Studio: **Options → Manage plugins → Find installed plugins**.

## Aufbau

```
Kompressor/
├── README.md          ← diese Datei
├── ANLEITUNG.md       ← ausführliche Anleitung für Einsteiger
├── Update-VisualKompressor.bat ← Doppelklick: holen, bauen, installieren
└── VisualKompressor/
    ├── CMakeLists.txt ← Bau-Rezept (lädt JUCE automatisch herunter)
    ├── README.md      ← was das Plugin kann, Regler, wie es funktioniert
    ├── screenshot.png
    └── Source/        ← der C++-Quellcode
```

Neue Plugins kommen später jeweils als eigener Ordner dazu.
