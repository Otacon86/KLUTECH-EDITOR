@echo off
setlocal enabledelayedexpansion

REM --- Pfadauflösung: Funktioniert sowohl aus Root als auch aus scripts\ ---
set "SCRIPT_DIR=%~dp0"
if "%SCRIPT_DIR%"=="" set "SCRIPT_DIR=."
set "ROOT_DIR=%SCRIPT_DIR:~0,-1%"
if "%ROOT_DIR%"=="" set "ROOT_DIR=%CD%"

set WATCOM=d:\watcom
set BIN_DIR=%ROOT_DIR%\bin
set RELEASES_DIR=%ROOT_DIR%\Releases
set SCRIPTS_DIR=%ROOT_DIR%\scripts
set TARGET=KHEDIT.EXE

REM --- Open Watcom Umgebung einrichten ---
if exist "%WATCOM%\owsetenv.bat" (
    call "%WATCOM%\owsetenv.bat"
) else (
    echo [FEHLER] Open Watcom nicht unter %WATCOM% gefunden.
    goto :error
)

where wcc  >nul 2>&1
if errorlevel 1 (
    echo [FEHLER] Open Watcom C-Compiler 'wcc' nicht gefunden.
    goto :error
)
where wasm >nul 2>&1
if errorlevel 1 (
    echo [FEHLER] Open Watcom Assembler 'wasm' nicht gefunden.
    goto :error
)
where wlink >nul 2>&1
if errorlevel 1 (
    echo [FEHLER] Open Watcom Linker 'wlink' nicht gefunden.
    goto :error
)

echo [KLUTECH] Starte sauberen Build...

REM --- Sauberen Build mit build.bat ausführen ---
if exist "build.bat" (
    call build.bat clean
) else (
    echo [WARNUNG] build.bat nicht im Root-Verzeichnis gefunden.
)

call build.bat

if errorlevel 1 (
    echo [FEHLER] Build fehlgeschlagen!
    goto :error
)

REM --- Zeitstempel der fertigen Datei auf 28.05.1986 01:31 setzen ---
powershell -NoProfile -Command "$dt = Get-Date '1986-05-28 01:31:00'; $p = '%BIN_DIR%\%TARGET%'; if (Test-Path $p) { Set-ItemProperty -Path $p -Name CreationTime -Value $dt; Set-ItemProperty -Path $p -Name LastWriteTime -Value $dt }"
if errorlevel 1 (
    echo [WARNUNG] Konnte Zeitstempel nicht setzen.
)

echo [OK] Zeitstempel gesetzt: 28.05.1986 01:31

REM --- Release-Packaging aufrufen ---
python %SCRIPTS_DIR%\pack_release.py

if errorlevel 1 (
    echo [FEHLER] Packaging fehlgeschlagen!
    goto :error
)

echo [OK] Release erfolgreich erstellt.
echo.
echo EXE: %BIN_DIR%\%TARGET%
echo IMG: %RELEASES_DIR%\khedit-144mb.img
echo ZIP: %RELEASES_DIR%\KLUTECH-EDITOR-bin.zip
goto :eof

:error
echo [FEHLER] Release Build fehlgeschlagen!
exit /b 1