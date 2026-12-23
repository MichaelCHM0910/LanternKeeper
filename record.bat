@echo off
rem Recording: start a new game, save to save_record.txt (save.txt is not touched)
cd /d "%~dp0"
set PATH=C:\msys64\ucrt64\bin;%PATH%
start "" "%~dp0LanternKeeper.exe" --fresh
