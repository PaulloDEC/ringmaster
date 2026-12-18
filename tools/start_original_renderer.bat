@echo off
rem Ringmaster: play with the game's ORIGINAL 1.13 renderer, for comparison.
rem Put this file and d3d_original.ren (the US 1.13 d3d.ren) in the game folder, next to CLIENT.EXE.
rem It swaps the renderers, starts the game, waits for it to close, then puts Ringmaster's back.
rem No settings are changed. The input proxy (mouse and start-up fixes) stays in place.
rem Note: the original renderer still crashes on alt-tab.
setlocal
cd /d "%~dp0"
if not exist "CLIENT.EXE" (
  echo This file must be in the game folder, next to CLIENT.EXE.
  pause & exit /b 1
)
if not exist "d3d_original.ren" (
  echo d3d_original.ren is missing. Copy the original 1.13 d3d.ren here under that name.
  pause & exit /b 1
)
rem a run that was interrupted (window closed while playing): put Ringmaster's renderer back first
if exist "d3d_ringmaster.ren" move /y "d3d_ringmaster.ren" "d3d.ren" >nul
move /y "d3d.ren" "d3d_ringmaster.ren" >nul || (echo Could not move d3d.ren aside. & pause & exit /b 1)
copy /y "d3d_original.ren" "d3d.ren" >nul || (move /y "d3d_ringmaster.ren" "d3d.ren" >nul & echo Could not copy the original renderer. & pause & exit /b 1)
echo Playing with the ORIGINAL renderer. Leave this window open; it restores Ringmaster's renderer when the game closes.
start "" /wait "%CD%\CLIENT.EXE" -windowtitle "The Nightmare Child" -exedir "%CD%" -rez "%CD%\psycho.rez" -rez "%CD%" -rez "%CD%\KPCPatch.rez"
move /y "d3d_ringmaster.ren" "d3d.ren" >nul
echo Ringmaster's renderer is back in place.
timeout /t 3 >nul
