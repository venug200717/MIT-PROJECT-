@echo off
cd /d "%~dp0"
where py >nul 2>&1
if not errorlevel 1 (
    py server.py --open
) else (
    python server.py --open
)
pause
