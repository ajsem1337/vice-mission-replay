@echo off
rem Double-click this file. It makes the folder "game" with the mission data from your own copy of the game.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\get-lists.ps1" %*
echo.
pause
