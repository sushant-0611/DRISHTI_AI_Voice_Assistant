@echo off
cd /d "%~dp0"
start "" pythonw -u server.py >> server_run.log 2>&1
