# Visual Kompressor (VST3 für FL Studio)

Ein Kompressor mit viel visuellem Feedback: Man sieht live, was der Kompressor mit dem Signal macht.

![Visual Kompressor](screenshot.png)

## Was man sieht

**1. Wellenform (links, läuft von rechts nach links, ca. 4 Sekunden)**

- **Grau-blau** = das Signal *vor* dem Kompressor (Eingang)
- **Orange** = das Signal *nach* dem Kompressor (Ausgang)
- Wo Grau über Orange hinausragt, wurde leiser gemacht. Genau das ist die Kompression.
- **Gelbe gestrichelte Linie** = Threshold. Was darüber liegt, wird angepackt.
- Die Höhe ist in dB skaliert (nicht linear), damit auch leise Stellen sichtbar sind.

**2. Gain-Reduction-Streifen (oben über der Wellenform)**

- Die **rote Linie** zeigt, wie viel dB gerade abgesenkt wird (oben 0 dB, unten -24 dB).
- Hier sieht man Attack und Release richtig gut: schneller Absturz beim Kick (Attack),
  langsames Zurückkommen danach (Release). Dreh mal am Release-Regler und schau zu.
- Die rote Linie ist dick, die Fläche darüber ist eingefärbt:
  - **Gelbe Linie mit Dreieck** = hier hat der Audio-Teil einen **Schlag** erkannt. Während der Protect-Zeit wird kein neuer Schlag erkannt.
  - **Blau = Attack** (der Kompressor packt zu, die Kurve steigt bis zum Gipfel).
  - **Schwarze Linie** = **Peak**, der höchste Punkt der Gain Reduction bei jedem Schlag.
  - **Grün = Release** (er lässt los). Vom Gipfel bis zum nächsten Tal ist es grün. Das klappt auch bei sehr langen Attack- und Release-Zeiten.
  - **Pinke Schraffur** (über allem) = **Protect/Hold**-Zeit ab dem Schlag (siehe Regler „Protect“).
  - Wo die Absenkung gerade gleich bleibt (z. B. Dauerton), bleibt die Fläche rot.
  - Gelbe Linie und blaue Farbe kommen aus derselben Rechnung im Audio-Teil: jeder Attack hat seine gelbe Linie (außer in der Protect-Zeit).
- **Legende anklicken:** Attack, Release, Protect/Hold, Peak und Schlag lassen sich per Klick
  ein- und ausblenden (ausgeblendet = gedimmt + durchgestrichen). Die Auswahl wird mit dem
  Projekt gespeichert. Eingang, Ausgang und Reduktion sind immer an.

**3. Kompressorkurve (Mitte)**

- x-Achse = Eingangspegel, y-Achse = Ausgangspegel, beides in dB.
- Die **orange Kurve** ist die Kennlinie. Sie ändert sich sofort, wenn du Threshold,
  Ratio, Knee oder Makeup drehst. Unter dem Threshold läuft sie parallel zur grauen
  1:1-Linie (nichts passiert), darüber wird sie flacher (je höher die Ratio, desto flacher).
- Der **gelb hinterlegte Bereich** ist das Knee (weicher Übergang).
- Der **weiße Punkt** sitzt immer auf der Kurve, und zwar dort, wo die *aktuelle* Absenkung
  hingehört. Beim Zupacken (Attack) läuft er die Kurve hoch, beim Loslassen (Release) langsam
  wieder herunter. Die **rote senkrechte Linie** darüber ist die aktuelle Absenkung.

**4. Kurven-Editor (rechts unten)** – hier formst du die Attack- (blau) und die Release-Kurve (grün).

- Ins Feld klicken und ziehen: Die Kurve **folgt der Maus** (hoch/runter).
  **Shift** gedrückt = feiner, **Doppelklick** = zurück auf Standard.
- **+ (bauchig):** schnell am Anfang, lange sanfte Annäherung am Ende (weich, natürlich).
- **0 (klassisch):** wie ein normaler Kompressor (Standard, so klang das Plugin bisher).
- **– (gestreckt):** langsamer Anfang, dann schlagartig (mehr Punch, Transienten kommen durch).
- Attack/Release-Regler bestimmen weiterhin die Zeit, die Kurve nur die Form.
  Beide Kurven („Attack Curve“, „Release Curve“) sind in FL Studio automatisierbar.

**5. GR-Balken (rechts)** – die aktuelle Gain Reduction als Zahl und Balken.

> Hinweis zu **Mix**: Die Anzeigen zeigen die Absenkung des Kompressors selbst.
> Bei Mix unter 100 % wird das trockene Signal dazugemischt, der Ausgang (orange) ist dann
> entsprechend weniger stark komprimiert.

## Kompressor-Typen (Schalter „Typ“ oben im Fenster)

Den Typ wechselst du mit dem Schalter oben: **Klick rechts/Mitte = nächster Typ**,
**Klick auf den linken Pfeil = vorheriger**, oder mit dem **Mausrad** durchblättern.
Die Punkte unter dem Namen zeigen, welcher Typ gerade aktiv ist.

Echte Hardware-Kompressoren klingen je nach Bauart sehr unterschiedlich. Der Visual Kompressor
ahmt das typische *Verhalten* der bekanntesten Bauarten nach (keine exakten Kopien).
Die Regler gelten bei allen Typen, jeder Typ verbiegt sie aber ein bisschen auf seine Art.

| Typ | Vorbild | Wie er arbeitet | Gut für |
|---|---|---|---|
| **Clean** | digitaler Kompressor | Genau nach Reglern, keine Färbung. So klang das Plugin bisher (Standard). | alles, wenn nur die Dynamik geändert werden soll |
| **VCA** | dbx 160, SSL-Bus-Kompressor | Misst die *Lautheit* (RMS, ca. 10 ms) statt jeder Spitze. Gleichmäßig und präzise, keine Färbung. | Drums, Mix-Bus („Kleber“) |
| **FET** | UREI 1176 | Misst *hinter* sich selbst (Rückkopplung), Attack 5× schneller, fast hartes Knie, leichte ungerade Obertöne = „Biss“. | Gesang, Snare, Bass, aggressiv nach vorne |
| **Opto** | Teletronix LA-2A | Sehr weiches Knie (+10 dB), Attack mindestens 10 ms. Release in zwei Stufen: kurze Spitzen lässt er schnell los, nach langer Kompression hält er die Hälfte länger fest. Ganz leichte Wärme. | Gesang, Bass, sanftes Glätten |
| **Röhre (Vari-Mu)** | Fairchild 670, Manley Vari-Mu | Riesiges Knie (+18 dB): je lauter, desto stärker komprimiert er (Ratio wächst mit dem Pegel). Etwas langsamer. Deutliche gerade Obertöne = „warm“. | Mix-Bus, Mastering, Gesang mit Wärme |
| **Vintage** | alte Röhren-/Band-Geräte | Rückkopplung + Opto-Release, Band-/Trafo-Sättigung und etwas weichere Höhen (ab ca. 12 kHz). | Loops, Drums, Lo-Fi, „alter“ Sound |

Tipps:
- Die **Kurve** in der Mitte zeigt das echte Knie des Typs (bei Röhre also eine sehr runde Kurve).
- Die Färbung (Obertöne) hängt vom Pegel ab: je lauter das Signal in den Kompressor geht,
  desto mehr „Farbe“. Mit **Mix** kannst du sie auch parallel dazumischen.
- Alte FL-Studio-Projekte laden automatisch mit **Clean** und klingen genau wie vorher.

## Regler

Die Regler sind in drei Gruppen sortiert: **PEGEL** (Threshold, Ratio, Knee),
**ZEIT** (Attack blau, Release grün, Protect pink, passend zur GR-Anzeige; mit SYNC-Knopf) und
**AUSGANG** (Makeup, Mix).

| Regler    | Bereich          | Was er macht |
|-----------|------------------|--------------|
| Threshold | -60 … 0 dB       | Ab diesem Pegel fängt der Kompressor an zu arbeiten |
| Ratio     | 1:1 … 20:1       | Wie stark komprimiert wird (4:1 = 4 dB rein über Threshold → 1 dB raus) |
| Knee      | 0 … 24 dB        | 0 = harter Einsatz, größer = weicherer, unauffälligerer Übergang |
| Attack    | 10 µs … 1 s      | Wie schnell er zupackt (kurz = Transienten weg, lang = mehr Punch). FET ist 5× schneller, Opto mind. 10 ms, Röhre 1,5× langsamer |
| Release   | 1 ms … 5 s       | Wie schnell er wieder loslässt. Röhre 1,5× langsamer, Opto/Vintage mit zweistufigem Release |
| Protect   | Aus … 2 s oder 1/64 … 2 Takte | Ab jedem erkannten **Schlag** (gelbe Linie) läuft die Protect-Zeit. Den ersten Schlag packt der Kompressor noch fertig an (höchstens 15 ms + Attack-Zeit, nicht stärker als dieser Schlag), danach kann bis zum Ende der Zeit **kein neuer Attack** beginnen: weitere Schläge rutschen durch. Release läuft normal. Mit **SYNC** (Knopf oben in der ZEIT-Gruppe) wählst du einen Notenwert (z. B. 1/4) im Songtempo, ohne Tempo vom Host gelten 120 BPM. Aus = wie bisher |
| Makeup    | -12 … +24 dB     | Lautstärke nach dem Komprimieren wieder anheben |
| Mix       | 0 … 100 %        | Dry/Wet für Parallelkompression (100 % = nur komprimiert) |
| Typ       | Clean … Vintage  | Bauart des Kompressors, siehe oben |
| Attack-/Release-Kurve | -100 … +100 % | Form der Kurven, im Kurven-Editor ziehen (0 = Standard) |

Alle Regler lassen sich in FL Studio automatisieren und werden mit dem Projekt gespeichert.

## Bauen unter Windows (einmalig einrichten)

1. **Visual Studio 2022 Community** installieren (kostenlos):
   https://visualstudio.microsoft.com/de/vs/community/
   Im Installer den Workload **„Desktopentwicklung mit C++“** anhaken.
   Damit sind Compiler und CMake schon dabei.
2. Das GitHub-Repo nach `C:\Dev\Kompressor` holen (wie das geht, steht ausführlich in
   [ANLEITUNG.md](../ANLEITUNG.md)). Dieses Plugin liegt dann in `C:\Dev\Kompressor\VisualKompressor`.

## Bauen und automatisch installieren

Das Plugin wird nach dem Bauen **automatisch** nach
`C:\Program Files\Common Files\VST3\` kopiert. Dafür braucht Windows Admin-Rechte:

Im Startmenü **„Developer PowerShell for VS“** suchen → Rechtsklick →
**„Als Administrator ausführen“**. Dann eingeben:

```powershell
cd C:\Dev\Kompressor\VisualKompressor
cmake -B build -A x64
cmake --build build --config Release
```

Beim ersten Mal lädt CMake JUCE automatisch aus dem Internet herunter (ca. 100 MB),
das dauert ein paar Minuten. Danach geht es schneller.

Am Ende der Ausgabe sollte eine Zeile wie
`-- Installing: C:/Program Files/Common Files/VST3/Visual Kompressor.vst3/...` stehen. Fertig.

> **Fehler „Visual Studio 17 2022 could not find any instance“ o. Ä.?**
> Dann hast du eine andere Visual-Studio-Version. Lass die Option `-G "..."` einfach weg
> (wie oben), dann nimmt CMake automatisch das installierte Visual Studio.
> Wenn du vorher schon mit falscher Einstellung probiert hast, lösch zuerst den Ordner `build`.

> **Fehler „Permission denied“ / „Zugriff verweigert“ beim Kopieren?**
> Die PowerShell wurde nicht als Administrator gestartet. Schließen, als Administrator neu öffnen,
> den Build-Befehl nochmal ausführen. Oder FL Studio ist noch offen und hält die Datei fest: FL Studio schließen.

> **Keine „Installing“-Zeile, dafür irgendwo `error`?**
> Dann ist das Bauen abgebrochen und es wurde nichts installiert. Die Zeilen mit `error` an Claude schicken.

Das gebaute Plugin liegt zusätzlich hier:
`build\VisualKompressor_artefacts\Release\VST3\Visual Kompressor.vst3`

## In FL Studio laden

1. FL Studio öffnen → **Options → Manage plugins** → **Find installed plugins** (bzw. „Start scan“).
2. Im Mixer auf einen freien Insert-Slot klicken → **Visual Kompressor** auswählen
   (zu finden unter Hersteller „Bebe Audio“).

Tipp: Wenn du den Code änderst und neu baust, FL Studio vorher schließen,
sonst ist die Datei gesperrt und kann nicht überschrieben werden.

## Wie funktioniert der Kompressor? (für Neugierige)

Die Kompression steckt in
`Source/PluginProcessor.cpp` (Funktion `processBlock`). Pro Sample:

1. **Pegel messen** – der lautere der beiden Kanäle (Stereo-Link), in dB umgerechnet.
2. **Kennlinie** (`computeGainReductionDb`) – wie viel dB abgesenkt werden soll.
3. **Glätten** – mit Attack bzw. Release.
4. **Anwenden** – Signal × Reduktion × Makeup, gemischt nach Mix.
5. **Für die Anzeige sammeln** – Alle ca. 7 ms werden Eingangs-Spitze, Ausgangs-Spitze
   und größte Absenkung zu einem kleinen Paket (`ScopeFrame`) zusammengefasst.

### Wie kommen die Daten sicher zur Oberfläche?

Der Audio-Thread darf nie warten, sonst knackst es. Deshalb gibt es die `ScopeFifo`
(in `PluginProcessor.h`): eine Warteschlange mit fest reserviertem Speicher, ohne Locks.
Der Audio-Thread legt Pakete hinein, die Oberfläche holt sie 60× pro Sekunde ab.
Ist das Plugin-Fenster zu und die Schlange voll, werden Pakete einfach verworfen.

Die Kurve wird mit **derselben Funktion** `computeGainReductionDb` gezeichnet, die auch
den Ton macht. Was du siehst, ist also genau das, was du hörst.

## Dateien

```
VisualKompressor/
├── CMakeLists.txt          Build-Konfiguration (Name, Hersteller, Format, PLUGIN_CODE Vkmp)
├── screenshot.png
└── Source/
    ├── PluginProcessor.h/.cpp   Audio-Verarbeitung, Parameter, ScopeFifo
    ├── PluginEditor.h/.cpp      Fenster, Regler, holt die Daten ab
    └── Visualisers.h/.cpp       Wellenform, Kompressorkurve, GR-Balken
```
