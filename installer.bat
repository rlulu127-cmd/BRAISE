@echo off
chcp 65001 >nul
title Braise - Installation
:: Demande les droits administrateur (le dossier VST3 est dans Program Files)
net session >nul 2>&1
if %errorlevel% neq 0 (
  powershell -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
  exit /b
)
cd /d "%~dp0"
set "DEST=%CommonProgramFiles%\VST3\Braise.vst3"
if not exist "Braise.vst3" (echo [ERREUR] Braise.vst3 introuvable a cote de ce fichier. & pause & exit /b 1)
if exist "%DEST%" rmdir /S /Q "%DEST%"
xcopy /E /I /Y "Braise.vst3" "%DEST%" >nul || (echo [ERREUR] Copie impossible. Fermez Reaper et relancez. & pause & exit /b 1)
echo.
echo  Braise est installe dans :
echo  %DEST%
echo.
echo  Dans Reaper : Options ^> Preferences ^> Plug-ins ^> VST ^> "Re-scan",
echo  puis bouton FX sur la piste ^> chercher "Braise".
pause
