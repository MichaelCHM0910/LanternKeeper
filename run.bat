@echo off
rem Add MSYS2 UCRT64 DLLs to PATH, then start the game
rem (the game itself switches to its own folder to find assets/)
set PATH=C:\msys64\ucrt64\bin;%PATH%
"%~dp0LanternKeeper.exe" %*
