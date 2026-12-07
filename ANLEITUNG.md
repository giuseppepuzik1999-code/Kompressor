# Anleitung: Von GitHub zum fertigen Plugin in FL Studio

Diese Anleitung erklärt alles von Null an. Du musst nichts über Git oder GitHub wissen.
Nimm dir beim ersten Mal ca. 30–60 Minuten Zeit (vor allem wegen der Installationen).
Danach dauert ein Update nur noch 2 Minuten.

**Inhalt**

1. [Was ist Git, was ist GitHub?](#1-was-ist-git-was-ist-github)
2. [Einmalig: Programme installieren](#2-einmalig-programme-installieren)
3. [Einmalig: Das Repo auf deinen PC holen („klonen“)](#3-einmalig-das-repo-auf-deinen-pc-holen-klonen)
4. [Plugin bauen und installieren (Windows)](#4-plugin-bauen-und-installieren-windows)
5. [In FL Studio laden und testen](#5-in-fl-studio-laden-und-testen)
6. [Später: Updates holen und neu bauen](#6-später-updates-holen-und-neu-bauen)
7. [Auf anderen Systemen testen (macOS, Linux)](#7-auf-anderen-systemen-testen-macos-linux)
8. [Wenn etwas schiefgeht](#8-wenn-etwas-schiefgeht)
9. [Mini-Wörterbuch](#9-mini-wörterbuch)

---

## 1. Was ist Git, was ist GitHub?

**Git** ist ein Programm, das sich jede Version deiner Dateien merkt. Stell es dir vor wie
den Undo-Verlauf in FL Studio, nur für einen ganzen Ordner und für immer gespeichert.
Jeder gespeicherte Stand heißt **Commit** und hat eine kurze Beschreibung,
z. B. „Release-Regler feiner einstellbar“.

**GitHub** ist eine Webseite, auf der so ein Git-Ordner online liegt. Den Online-Ordner nennt
man **Repository** (kurz **Repo**). Dein Repo heißt `Kompressor`:
https://github.com/giuseppepuzik1999-code/Kompressor

**So arbeiten wir zusammen:**

```
  Claude                     GitHub (online)                 Dein PC
  ändert Code   ── push ──►  Repo „Kompressor“  ── pull ──►  C:\Dev\Kompressor
                                                                   │
                                                              bauen (cmake)
                                                                   │
                                                        C:\Program Files\Common Files\VST3
                                                                   │
                                                               FL Studio
```

- Wenn Claude etwas am Plugin ändert, wird es ins Repo hochgeladen (**push**).
- Du holst dir die neueste Version auf deinen PC (**pull**).
- Dann baust du das Plugin und testest es in FL Studio.
- Du kannst das auf jedem Computer machen, auch auf einem Mac oder unter Linux.

Einmal am Anfang lädst du das ganze Repo herunter, das nennt man **klonen** (clone).
Danach holst du nur noch die Änderungen (**pull**).

---

## 2. Einmalig: Programme installieren

Du brauchst drei Dinge. Wenn du die Plugins schon mal gebaut hast, hast du Nr. 1 schon.

### 2.1 Visual Studio 2022 Community (der C++-Compiler)

Falls noch nicht installiert:

1. https://visualstudio.microsoft.com/de/vs/community/ öffnen und herunterladen (kostenlos).
2. Im Installer den Haken bei **„Desktopentwicklung mit C++“** setzen und installieren.
   Damit ist auch **CMake** dabei. Du musst CMake nicht extra installieren.

### 2.2 Git

Hier hast du zwei Möglichkeiten. **Ich empfehle Weg A und B zusammen:** Git (B) brauchst du
sowieso für die Befehle in der PowerShell, GitHub Desktop (A) ist bequem zum Anschauen.
Wenn du nur eins willst: nimm **B**, dann passen alle Befehle in dieser Anleitung 1:1.

**Weg A: GitHub Desktop (Programm mit Knöpfen)**

1. https://desktop.github.com öffnen → **Download for Windows** → installieren.
2. Beim ersten Start **Sign in to GitHub.com** klicken und mit deinem GitHub-Konto anmelden
   (es öffnet sich der Browser, dort bestätigen).
3. Name und E-Mail abfragen lassen, einfach so übernehmen → **Finish**.

**Weg B: Git für Windows (für die PowerShell)**

1. https://git-scm.com/download/win öffnen → der Download startet von selbst
   (sonst auf **„Click here to download“** klicken).
2. Installer starten. Er stellt sehr viele Fragen. **Bei allen einfach „Next“ klicken**,
   die Voreinstellungen passen. Am Ende **Install**.
3. Prüfen: Eine **neue** PowerShell öffnen (alte Fenster kennen Git noch nicht) und eingeben:
   ```powershell
   git --version
   ```
   Es sollte so etwas wie `git version 2.47.0.windows.1` erscheinen. Dann klappt es.

---

## 3. Einmalig: Das Repo auf deinen PC holen („klonen“)

Wir legen das Repo nach **`C:\Dev\Kompressor`**. Der Visual Kompressor liegt dann in
`C:\Dev\Kompressor\VisualKompressor`.

> Falls du noch alte Ordner von früher hast (z. B. `C:\Dev\VisualKompressor` oder
> `C:\Dev\SimpleKompressor` aus den ZIP-Dateien): Die kannst du löschen. Ab jetzt
> kommt alles aus GitHub.

### Weg A: Mit GitHub Desktop

1. GitHub Desktop öffnen → oben **File → Clone repository…**
2. Reiter **GitHub.com** → in der Liste **`giuseppepuzik1999-code/Kompressor`** auswählen.
3. Unten bei **Local path** eintragen: `C:\Dev\Kompressor`
4. **Clone** klicken. Fertig, der Ordner ist da.

### Weg B: Mit der PowerShell

1. Im Startmenü **„PowerShell“** öffnen (hier noch kein Administrator nötig).
2. Diese Befehle nacheinander eingeben (jeweils Enter drücken):
   ```powershell
   mkdir C:\Dev -Force
   cd C:\Dev
   git clone https://github.com/giuseppepuzik1999-code/Kompressor.git
   ```
3. Weil dein Repo privat ist, fragt Git beim ersten Mal nach der Anmeldung. Es öffnet sich ein
   Fenster **„Connect to GitHub“** → **Sign in with your browser** → im Browser bestätigen.
   Das musst du nur einmal machen, Windows merkt es sich.
4. Am Ende steht `done.` und es gibt den Ordner `C:\Dev\Kompressor`.

**Prüfen:** Im Explorer `C:\Dev\Kompressor` öffnen. Darin liegen `README.md`, `ANLEITUNG.md`
und der Ordner `VisualKompressor`. Wenn ja, alles richtig.

---

## 4. Plugin bauen und installieren (Windows)

„Bauen“ heißt: Aus dem Quellcode (Textdateien) wird das fertige Plugin
(`Visual Kompressor.vst3`) gemacht. Das erledigt CMake zusammen mit Visual Studio.

1. **FL Studio schließen.** (Sonst ist die alte Plugin-Datei gesperrt.)
2. Im Startmenü **„Developer PowerShell for VS 2022“** suchen →
   **Rechtsklick → „Als Administrator ausführen“** → bei der Windows-Frage **Ja**.
   Administrator ist nötig, weil das Plugin nach `C:\Program Files\...` kopiert wird.
3. Diese drei Befehle nacheinander eingeben:
   ```powershell
   cd C:\Dev\Kompressor\VisualKompressor
   cmake -B build -A x64
   cmake --build build --config Release
   ```
   - Der **erste** Befehl wechselt in den Plugin-Ordner.
   - Der **zweite** bereitet alles vor. Beim allerersten Mal lädt er JUCE herunter
     (ca. 100 MB), das kann ein paar Minuten dauern. Wichtig: **kein `-G ...`** dahinter
     schreiben, CMake findet Visual Studio von selbst.
   - Der **dritte** baut das Plugin wirklich. Das dauert beim ersten Mal 2–5 Minuten,
     es laufen viele Zeilen durch. Das ist normal.
4. Ganz am Ende sollte eine Zeile ähnlich wie diese stehen:
   ```
   -- Installing: C:/Program Files/Common Files/VST3/Visual Kompressor.vst3/...
   ```
   Dann ist das Plugin installiert. 🎉

Steht stattdessen irgendwo `error`, schau in [Abschnitt 8](#8-wenn-etwas-schiefgeht).

> **Abkürzung:** Statt der Befehle oben kannst du auch einfach im Ordner `C:\Dev\Kompressor`
> doppelt auf **`Update-VisualKompressor.bat`** klicken. Wie das genau abläuft, steht in
> [Abschnitt 6](#6-später-updates-holen-und-neu-bauen).

---

## 5. In FL Studio laden und testen

1. FL Studio öffnen.
2. **Options → Manage plugins** → **Find installed plugins** (bzw. „Start scan“) klicken.
   FL Studio durchsucht jetzt `C:\Program Files\Common Files\VST3` und findet das Plugin.
3. Mixer öffnen (F9) → einen Kanal wählen → auf einen freien **Insert-Slot** klicken →
   **Visual Kompressor** auswählen (Hersteller **„Bebe Audio“**).
4. Testen, z. B. so:
   - Einen Drum-Loop auf den Kanal legen und abspielen.
   - Threshold runterdrehen: Die rote Gain-Reduction-Linie sollte ausschlagen und
     die orange Wellenform kleiner werden als die grau-blaue.
   - Ratio, Attack und Release drehen und hören/sehen, was passiert.
   - Oben beim **Typ**-Schalter (Klick oder Mausrad) zwischen Clean, VCA, FET, Opto, Röhre und Vintage umschalten
     und vergleichen (was die Typen machen, steht in `VisualKompressor/README.md`).
   - Projekt speichern, FL Studio schließen, wieder öffnen: Die Reglerstellungen sollten noch da sein.

Wenn dir etwas auffällt (klingt komisch, Anzeige ruckelt, Absturz …), schreib es Claude im Projekt.
Am besten mit einem Screenshot und was du genau gemacht hast.

---

## 6. Später: Updates holen und neu bauen

Wenn Claude etwas geändert hat, sagt Claude dir Bescheid.

### Am einfachsten: Doppelklick auf `Update-VisualKompressor.bat`

Im Ordner `C:\Dev\Kompressor` liegt die Datei **`Update-VisualKompressor.bat`**.
Die macht alles auf einmal:

1. **FL Studio schließen.** (Die Datei merkt es auch und erinnert dich daran.)
2. Im Explorer `C:\Dev\Kompressor` öffnen → **Doppelklick auf `Update-VisualKompressor.bat`**.
3. Ein schwarzes Fenster geht auf und holt die neueste Version von GitHub (`git pull`).
4. Dann fragt Windows **„Möchten Sie zulassen, dass …?“** → **Ja** klicken.
   Das sind die Admin-Rechte zum Installieren. Danach geht ein **zweites** schwarzes Fenster
   auf, in dem das Plugin gebaut wird. Das erste Fenster schließt sich von selbst.
5. Warten, bis **„Fertig! Visual Kompressor ist installiert“** erscheint →
   eine Taste drücken → FL Studio öffnen.

Gut zu wissen:

- Die Datei findet Visual Studio und CMake selbst. Du brauchst dafür **keine**
  Developer PowerShell.
- Sie geht immer in den richtigen Ordner (`VisualKompressor`), egal von wo du sie startest.
  Sie muss nur im Repo-Ordner liegen bleiben (nicht woandershin verschieben; eine
  **Verknüpfung** auf den Desktop ist aber okay: Rechtsklick → Senden an → Desktop).
- Wenn **Git nicht installiert** ist (du nur GitHub Desktop hast), überspringt sie den
  Download und sagt dir, dass du vorher in GitHub Desktop auf **Fetch origin** und
  **Pull origin** klicken sollst. Danach einfach eine Taste drücken, dann baut sie weiter.
- Bei einem Fehler bleibt das Fenster offen. Dann die letzten 20–30 Zeilen markieren,
  kopieren und Claude schicken.
- Die Datei funktioniert auch beim allerersten Bauen (Abschnitt 4).

### Von Hand (falls du sehen willst, was passiert)

1. **FL Studio schließen.**
2. **Developer PowerShell for VS 2022 als Administrator** öffnen (wie in Abschnitt 4).
3. Eingeben:
   ```powershell
   cd C:\Dev\Kompressor
   git pull
   cd VisualKompressor
   cmake --build build --config Release
   ```
   - `git pull` holt alle Änderungen von GitHub. Es zeigt kurz an, welche Dateien sich
     geändert haben. Steht da `Already up to date.`, gab es nichts Neues.
   - Der Build-Befehl baut neu und installiert automatisch. Es reicht dieser eine Befehl,
     `cmake -B build -A x64` brauchst du nur beim allerersten Mal (oder nachdem du den
     Ordner `build` gelöscht hast).
4. FL Studio öffnen. Meist ist kein neuer Scan nötig. Wenn das Plugin nicht auftaucht
   oder alt aussieht: **Find installed plugins** nochmal klicken.

**Mit GitHub Desktop** statt `git pull`: Programm öffnen → oben **Fetch origin** klicken →
wenn der Knopf zu **Pull origin** wird, nochmal draufklicken. Danach in der PowerShell nur
noch die Zeilen `cd C:\Dev\Kompressor\VisualKompressor` und
`cmake --build build --config Release`.

> **Wichtig:** Ändere die Dateien im Ordner `C:\Dev\Kompressor` am besten nicht selbst.
> Sonst kann `git pull` sich beschweren, weil deine Änderung und Claudes Änderung
> kollidieren. Was dann zu tun ist, steht in Abschnitt 8. Der Ordner `build` ist davon
> ausgenommen, der wird von Git ignoriert.

**Ältere Version anschauen?** Auf GitHub im Repo oben auf **Commits** klicken. Dort siehst du
jede Änderung mit Datum und Beschreibung, und mit einem Klick, welche Zeilen sich geändert haben.

---

## 7. Auf anderen Systemen testen (macOS, Linux)

Der Code ist für alle Systeme gleich, nur die Werkzeuge sind anders. Das Plugin wird nach
dem Bauen automatisch in den VST3-Standardordner des jeweiligen Systems kopiert:

| System  | Ordner |
|---------|--------|
| Windows | `C:\Program Files\Common Files\VST3` |
| macOS   | `~/Library/Audio/Plug-Ins/VST3` (`~` ist dein Benutzerordner) |
| Linux   | `~/.vst3` |

Auf macOS und Linux brauchst du **keinen** Administrator, weil das im eigenen Benutzerordner liegt.

### Ohne selbst zu bauen: fertige Plugins von GitHub laden

GitHub baut das Plugin bei jeder Änderung automatisch für **Windows** (macOS ist zurzeit pausiert) und testet es
mit [pluginval](https://github.com/Tracktion/pluginval) (lädt das Plugin wie eine DAW, schickt
Audio durch, dreht an allen Reglern). Das Ergebnis kannst du einfach herunterladen:

1. Im Repo oben auf den Reiter **Actions** klicken.
2. Links **Build und Test** wählen und den obersten Lauf anklicken
   (grüner Haken ✅ = gebaut und Test bestanden, rotes ✖ = Fehler).
3. Ganz unten bei **Artifacts** auf `VisualKompressor-Windows-VST3` oder
   `VisualKompressor-macOS-VST3` klicken. Es lädt eine `.zip` herunter.
   (Du musst bei GitHub angemeldet sein. Artifacts werden nach 30 Tagen gelöscht.)
4. **Windows:** Zip entpacken, den Ordner `Visual Kompressor.vst3` nach
   `C:\Program Files\Common Files\VST3` kopieren (Windows fragt nach Admin-Rechten).
5. **macOS:** Zip entpacken, darin ist noch eine `Visual Kompressor.vst3.zip`, die per
   Doppelklick auch entpacken. `Visual Kompressor.vst3` nach `~/Library/Audio/Plug-Ins/VST3`
   ziehen. Weil das Plugin nicht bei Apple registriert ist, blockiert macOS es zuerst.
   Einmal im Terminal ausführen, dann geht es:
   ```bash
   xattr -cr ~/Library/Audio/Plug-Ins/VST3/"Visual Kompressor.vst3"
   ```
6. In der DAW Plugins neu scannen lassen.

Ein Lauf dauert ca. 10–20 Minuten. Starten kannst du ihn auch von Hand: **Actions →
Build und Test → Run workflow**.

### macOS (selbst bauen)

1. **Terminal** öffnen (Programme → Dienstprogramme → Terminal).
2. Werkzeuge installieren:
   ```bash
   xcode-select --install
   ```
   (installiert Compiler und Git, ein Fenster fragt nach Bestätigung). Dann CMake:
   entweder von https://cmake.org/download/ (die `.dmg`, danach in der CMake-App
   **Tools → How to Install For Command Line Use** befolgen) oder mit
   [Homebrew](https://brew.sh): `brew install cmake`.
3. Klonen, bauen, installieren:
   ```bash
   mkdir -p ~/Dev && cd ~/Dev
   git clone https://github.com/giuseppepuzik1999-code/Kompressor.git
   cd Kompressor/VisualKompressor
   cmake -B build -DCMAKE_BUILD_TYPE=Release
   cmake --build build --config Release -j 8
   ```
   Beim `git clone` fragt der Mac nach Benutzername und Passwort. Als Passwort geht **nicht**
   dein GitHub-Passwort, sondern nur ein „Personal Access Token“: auf GitHub
   **Settings → Developer settings → Personal access tokens → Tokens (classic) →
   Generate new token**, Haken bei `repo`, Token kopieren und als Passwort einfügen.
   (Einfacher: GitHub Desktop gibt es auch für den Mac, dann wie in Abschnitt 3, Weg A.)
4. Testen: FL Studio für Mac, Reaper (kostenlos testbar, https://reaper.fm) oder
   Ableton Live öffnen und Plugins neu scannen lassen.
5. Updates später:
   ```bash
   cd ~/Dev/Kompressor && git pull
   cd VisualKompressor && cmake --build build --config Release -j 8
   ```

### Linux (z. B. Ubuntu)

1. Terminal öffnen und Werkzeuge + Bibliotheken installieren:
   ```bash
   sudo apt update
   sudo apt install git cmake build-essential pkg-config \
       libasound2-dev libfreetype-dev libfontconfig1-dev \
       libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxext-dev
   ```
2. Klonen, bauen, installieren (zur Anmeldung wie beim Mac ein Token als Passwort):
   ```bash
   mkdir -p ~/Dev && cd ~/Dev
   git clone https://github.com/giuseppepuzik1999-code/Kompressor.git
   cd Kompressor/VisualKompressor
   cmake -B build -DCMAKE_BUILD_TYPE=Release
   cmake --build build -j 8
   ```
3. Das Plugin liegt danach in `~/.vst3/Visual Kompressor.vst3`.
4. Testen in Reaper für Linux (https://reaper.fm), Bitwig Studio oder Ardour:
   Plugins neu scannen lassen und den Visual Kompressor auf eine Spur legen.

---

## 8. Wenn etwas schiefgeht

**`git` wird nicht erkannt** („Die Benennung "git" wurde nicht … erkannt“)
→ Git ist nicht installiert, oder das PowerShell-Fenster war schon vor der Installation offen.
Fenster schließen und neu öffnen. Sonst Abschnitt 2.2 Weg B wiederholen.

**`cmake` wird nicht erkannt**
→ Du bist in der normalen PowerShell. Nimm **„Developer PowerShell for VS 2022“**.

**`fatal: destination path 'Kompressor' already exists`** beim Klonen
→ Der Ordner ist schon da, du hast schon geklont. Nimm einfach `git pull` (Abschnitt 6).

**`Repository not found`** oder Anmeldung klappt nicht
→ Prüfen, ob du bei GitHub mit dem richtigen Konto (`giuseppepuzik1999-code`) angemeldet bist.

**`git pull` meldet „Your local changes … would be overwritten“**
→ Du (oder ein Programm) hast eine Datei im Repo geändert. Wenn du die Änderung nicht
brauchst, wirf sie weg und hol dann die neue Version:
```powershell
git stash
git pull
```
(`git stash` legt deine Änderungen beiseite, sie sind nicht weg. Mit `git stash pop` holst du
sie zurück, falls doch.)

**„Permission denied“ / „Zugriff verweigert“ beim Bauen**
→ PowerShell nicht als Administrator gestartet, oder FL Studio war noch offen.
FL Studio schließen, PowerShell als Administrator neu öffnen, Build-Befehl wiederholen.

**„could not find any instance of Visual Studio“** o. Ä.
→ Du hast irgendwann `-G "..."` mitgegeben. Den Ordner `build` löschen und
`cmake -B build -A x64` ohne `-G` ausführen.

**Seltsame Fehler nach einem Update**
→ Neu anfangen hilft oft: den Ordner `C:\Dev\Kompressor\VisualKompressor\build` löschen und
dann wieder beide Befehle:
```powershell
cmake -B build -A x64
cmake --build build --config Release
```

**Irgendwo steht `error` und du weißt nicht weiter**
→ Die letzten 20–30 Zeilen der Ausgabe kopieren (markieren, Rechtsklick) und Claude schicken.

---

## 9. Mini-Wörterbuch

| Wort | Bedeutung |
|------|-----------|
| **Git** | Programm, das alle Versionen eines Ordners speichert |
| **GitHub** | Webseite, auf der Git-Ordner online liegen |
| **Repository / Repo** | Ein Projektordner unter Git, hier: `Kompressor` |
| **Klonen (clone)** | Das Repo das erste Mal komplett herunterladen |
| **Pull** | Neue Änderungen von GitHub auf deinen PC holen |
| **Push** | Änderungen von einem PC zu GitHub hochladen (macht Claude) |
| **Commit** | Ein gespeicherter Stand mit kurzer Beschreibung |
| **Branch** | Ein Seitenzweig für Experimente. Wir arbeiten auf `main`, dem Hauptzweig |
| **CMake** | Programm, das aus dem Quellcode ein Bau-Projekt macht |
| **Bauen / Build** | Quellcode in ein fertiges Plugin verwandeln |
| **JUCE** | Die Programmier-Bibliothek, mit der das Plugin gemacht ist |
| **VST3** | Das Plugin-Format, das FL Studio und andere DAWs laden |
