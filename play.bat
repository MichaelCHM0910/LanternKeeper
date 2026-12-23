@echo off
rem Play normally: uses save.txt
cd /d "%~dp0"
set PATH=C:\msys64\ucrt64\bin;%PATH%
start "" "%~dp0LanternKeeper.exe"
