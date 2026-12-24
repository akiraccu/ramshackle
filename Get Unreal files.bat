@echo off
rem Run this once before opening the project. It copies Epic files from your own Unreal Engine 5.9.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0setup\get_mannequins.ps1"
pause
