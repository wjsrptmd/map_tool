@echo off
cd /d "%~dp0"
"x64\Release\map_tool.exe" --battle-test %*
if errorlevel 1 pause
