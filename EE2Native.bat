@echo off
rem Double-click this file to open EE2Native in your browser.
cd /d "%~dp0"
set "PYTHONIOENCODING=utf-8"
where py >nul 2>nul && (py -3 ee2native.py %* & goto end)
where python >nul 2>nul && (python ee2native.py %* & goto end)
echo Install Python 3 from https://www.python.org/downloads/ first, with "Add python.exe to PATH" switched on.
:end
if errorlevel 1 pause
