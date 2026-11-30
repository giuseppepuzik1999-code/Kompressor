@echo off
setlocal
rem ==========================================================================
rem  Visual Kompressor aktualisieren: Doppelklick genuegt.
rem   1. Neueste Version von GitHub holen (git pull)
rem   2. Sich selbst als Administrator neu starten (Windows fragt nach)
rem   3. Plugin bauen, es landet in C:\Program Files\Common Files\VST3
rem  Vorher FL Studio schliessen!
rem ==========================================================================

rem Immer im Ordner dieser Datei arbeiten (= Repo-Ordner, z. B. C:\Dev\Kompressor)
cd /d "%~dp0"
set "PLUGIN_DIR=%~dp0VisualKompressor"

if /i "%~1"=="--build" goto build

echo.
echo === Visual Kompressor aktualisieren ===
echo.

rem --- FL Studio offen? Dann kann die Plugin-Datei nicht ueberschrieben werden.
tasklist /fi "imagename eq FL64.exe" 2>nul | find /i "FL64.exe" >nul && goto flopen
tasklist /fi "imagename eq FL.exe" 2>nul | find /i "FL.exe" >nul && goto flopen
goto pull

:flopen
echo [!] FL Studio ist noch offen. Bitte FL Studio schliessen
echo     und dann eine Taste druecken.
pause >nul
goto pull

rem --- Schritt 1: git pull (als normaler Benutzer, nicht als Admin)
:pull
echo [1/3] Neueste Version von GitHub holen ...
where git >nul 2>nul
if errorlevel 1 goto nogit
git pull
if errorlevel 1 goto pullfailed
goto elevate

:nogit
echo.
echo [!] Git wurde nicht gefunden, der Download wird uebersprungen.
echo     Bitte vorher in GitHub Desktop auf "Fetch origin" und dann
echo     auf "Pull origin" klicken. Dann wird hier die neue Version gebaut.
echo.
pause
goto elevate

:pullfailed
echo.
echo [!] "git pull" hat nicht geklappt, siehe Meldung oben.
echo     Haeufigster Grund: Dateien im Repo wurden von Hand geaendert.
echo     Loesung steht in ANLEITUNG.md, Abschnitt 8.
echo     Taste druecken, um trotzdem den aktuellen Stand zu bauen,
echo     oder das Fenster schliessen, um abzubrechen.
pause >nul
goto elevate

rem --- Schritt 2: als Administrator neu starten (fuer C:\Program Files)
:elevate
net session >nul 2>&1
if not errorlevel 1 goto build
echo.
echo [2/3] Fuer die Installation braucht Windows Admin-Rechte.
echo       Gleich kommt eine Windows-Frage, bitte mit "Ja" bestaetigen.
echo       Der Bau laeuft dann in einem neuen Fenster weiter.
powershell -NoProfile -ExecutionPolicy Bypass -Command "Start-Process -FilePath $env:ComSpec -ArgumentList ('/c \"\"' + '%~f0' + '\" --build\"') -Verb RunAs"
if errorlevel 1 (
    echo.
    echo [!] Admin-Rechte wurden abgelehnt. Ohne die kann das Plugin
    echo     nicht installiert werden.
    pause
)
exit /b

rem --- Schritt 3: bauen
:build
echo.
echo [3/3] Plugin bauen und installieren ...
echo.
if not exist "%PLUGIN_DIR%\CMakeLists.txt" goto noplugin

rem cmake kommt mit Visual Studio. Falls es nicht im PATH ist,
rem die Visual-Studio-Umgebung laden (wie die "Developer PowerShell").
where cmake >nul 2>nul
if not errorlevel 1 goto havecmake
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto novs
set "VSPATH="
for /f "usebackq delims=" %%i in (`""%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath"`) do set "VSPATH=%%i"
if not defined VSPATH goto novs
call "%VSPATH%\Common7\Tools\VsDevCmd.bat" -arch=amd64 -no_logo
where cmake >nul 2>nul
if errorlevel 1 goto novs

:havecmake
cd /d "%PLUGIN_DIR%"
cmake -B build -A x64
if errorlevel 1 goto buildfailed
cmake --build build --config Release
if errorlevel 1 goto buildfailed

echo.
echo ==========================================================
echo  Fertig! Visual Kompressor ist installiert in
echo  C:\Program Files\Common Files\VST3
echo  Jetzt FL Studio oeffnen. Falls das Plugin fehlt:
echo  Options - Manage plugins - Find installed plugins
echo ==========================================================
echo.
pause
exit /b 0

:buildfailed
echo.
echo [!] Beim Bauen ist ein Fehler passiert, siehe Meldungen oben.
echo     War FL Studio noch offen? Dann schliessen und nochmal starten.
echo     Sonst die letzten 20-30 Zeilen markieren, kopieren und an Claude schicken.
echo     Tipp: Bei seltsamen Fehlern hilft oft, den Ordner
echo     VisualKompressor\build zu loeschen und die Datei nochmal zu starten.
echo.
pause
exit /b 1

:novs
echo.
echo [!] CMake / Visual Studio 2022 wurde nicht gefunden.
echo     Bitte Visual Studio 2022 Community mit
echo     "Desktopentwicklung mit C++" installieren, siehe ANLEITUNG.md.
echo.
pause
exit /b 1

:noplugin
echo.
echo [!] Der Ordner VisualKompressor wurde neben dieser Datei nicht gefunden:
echo     %PLUGIN_DIR%
echo     Die .bat muss direkt im Repo-Ordner liegen, z. B. C:\Dev\Kompressor.
echo.
pause
exit /b 1
