@echo off
chcp 65001 >nul
title Braise - Compilation
echo ============================================
echo   Braise - compilation du VST3 (Windows)
echo   Prerequis : Visual Studio 2022 (C++) + CMake + Git
echo ============================================
cd /d "%~dp0"
where cmake >nul 2>nul || (echo [ERREUR] CMake introuvable. Installez-le : https://cmake.org/download/ & pause & exit /b 1)
cmake -B build -G "Visual Studio 17 2022" -A x64 || (echo [ERREUR] Configuration ratee. & pause & exit /b 1)
cmake --build build --config Release --target Braise_VST3 Braise_Standalone --parallel || (echo [ERREUR] Compilation ratee. & pause & exit /b 1)
if not exist out mkdir out
xcopy /E /I /Y "build\Braise_artefacts\Release\VST3\Braise.vst3" "out\Braise.vst3" >nul
copy /Y "build\Braise_artefacts\Release\Standalone\Braise.exe" "out\" >nul
copy /Y installer.bat "out\" >nul
echo.
echo OK ! Le plugin est dans le dossier "out".
echo Lancez out\installer.bat pour l'installer dans Reaper.
pause
