@echo off
REM Voraussetzung: Visual Studio 2022 (Workload "Desktopentwicklung mit C++") und CMake
cd /d "%~dp0"
cmake -B build -G "Visual Studio 17 2022" -A x64 || goto :err
cmake --build build --config Release --parallel || goto :err
echo.
echo Fertig:
echo   Standalone: build\AutotuneLive_artefacts\Release\Standalone\Autotune Live.exe
echo   VST3:       build\AutotuneLive_artefacts\Release\VST3\Autotune Live.vst3
echo   (VST3-Ordner nach C:\Program Files\Common Files\VST3 kopieren)
pause & exit /b 0
:err
echo Build fehlgeschlagen.
pause
