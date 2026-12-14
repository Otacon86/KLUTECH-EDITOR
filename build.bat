@echo off
setlocal

set "ROOT_DIR=%~dp0"
if "%ROOT_DIR:~-1%"=="\" set "ROOT_DIR=%ROOT_DIR:~0,-1%"

set "WATCOM=d:\watcom"
set "TARGET=KHEDIT.EXE"
set "BIN_DIR=%ROOT_DIR%\bin"
set "OBJ_DIR=%ROOT_DIR%\obj"
set "SRC_DIR=%ROOT_DIR%\src\KHEdit"

if exist "%WATCOM%\owsetenv.bat" (
    call "%WATCOM%\owsetenv.bat"
) else (
    echo [FEHLER] Open Watcom nicht unter %WATCOM% gefunden.
    goto :error
)

set "PATH=%WATCOM%\binnt;%WATCOM%\binw;%PATH%"
set "LIB=%WATCOM%\lib286;%LIB%"
set "INCLUDE=%WATCOM%\h;%WATCOM%\h\nt;%INCLUDE%"

if /I "%1"=="clean" goto :clean

if not exist "%OBJ_DIR%" mkdir "%OBJ_DIR%"
if not exist "%BIN_DIR%" mkdir "%BIN_DIR%"

wasm -0 -mt -zq -fo="%OBJ_DIR%\ui.obj" "%SRC_DIR%\ui.asm"
if errorlevel 1 goto :error

wcc -ecc -0 -os -wx -zq -I="%SRC_DIR%" -fo="%OBJ_DIR%\khedit.obj" "%SRC_DIR%\khedit.c"
if errorlevel 1 goto :error

wlink system dos name %BIN_DIR%\%TARGET% option quiet option map=%OBJ_DIR%\khedit.map file %OBJ_DIR%\khedit.obj,%OBJ_DIR%\ui.obj
if errorlevel 1 goto :error

powershell -NoProfile -Command "$dt = Get-Date -Year 1986 -Month 5 -Day 28 -Hour 1 -Minute 31 -Second 0; $p = '%BIN_DIR%\%TARGET%'; if (Test-Path $p) { Set-ItemProperty -Path $p -Name CreationTime -Value $dt; Set-ItemProperty -Path $p -Name LastWriteTime -Value $dt }"
if errorlevel 1 goto :error

echo [OK] %TARGET% liegt in %BIN_DIR%
dir "%BIN_DIR%\%TARGET%"
goto :eof

:clean
if exist "%OBJ_DIR%" rmdir /s /q "%OBJ_DIR%"
if exist "%BIN_DIR%" rmdir /s /q "%BIN_DIR%"
echo [OK] Bereinigt.
goto :eof

:error
echo [FEHLER] Build fehlgeschlagen!
exit /b 1