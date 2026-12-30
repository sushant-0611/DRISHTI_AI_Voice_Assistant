@echo off
setlocal
title Drishti Lab Assistant - Laptop Setup

:: firewall rules need admin
net session >nul 2>&1
if errorlevel 1 (
  echo Requesting admin rights...
  powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
  exit /b
)

cd /d "%~dp0"
echo ============================================
echo  Drishti Lab Assistant - Laptop Setup
echo  Folder: %CD%
echo ============================================
echo.

echo [1/5] Checking Python...
python --version >nul 2>&1
if errorlevel 1 (
  echo    Python not found!
  echo    Install Python 3.11 from https://www.python.org/downloads/
  echo    IMPORTANT: tick "Add python.exe to PATH", then run this file again.
  pause
  exit /b 1
)
python --version

echo.
echo [2/5] Installing Python packages...
python -m pip install -q -r requirements.txt
if errorlevel 1 (
  echo    pip install failed. Check internet connection and try again.
  pause
  exit /b 1
)
echo    Done

echo.
echo [3/5] Gemini API key...
if exist api_key.txt goto keydone
echo    Create a key at https://aistudio.google.com (Get API key)
set /p GKEY=   Paste Gemini API key: 
if "%GKEY%"=="" echo    Skipped - paste the key into api_key.txt later.
if not "%GKEY%"=="" >api_key.txt echo %GKEY%
:keydone
if exist api_key.txt echo    api_key.txt OK

echo.
echo [4/5] Firewall rules (TCP 5000, UDP 5001)...
netsh advfirewall firewall delete rule name="Drishti Server TCP" >nul 2>&1
netsh advfirewall firewall add rule name="Drishti Server TCP" dir=in action=allow protocol=TCP localport=5000 >nul
netsh advfirewall firewall delete rule name="Drishti Server UDP" >nul 2>&1
netsh advfirewall firewall add rule name="Drishti Server UDP" dir=in action=allow protocol=UDP localport=5001 >nul
echo    Done

echo.
echo [5/5] Auto-start on login...
set "STARTUP=%APPDATA%\Microsoft\Windows\Start Menu\Programs\Startup"
> "%STARTUP%\Drishti Server.cmd" echo @echo off
>> "%STARTUP%\Drishti Server.cmd" echo call "%~dp0start_server.cmd"
echo    Added to Startup folder

echo.
echo Starting server now...
call start_server.cmd
timeout /t 4 >nul
netstat -an | findstr ":5000" | findstr LISTENING >nul
if errorlevel 1 (
  echo    WARNING: server did not start. Run start_server.cmd and check server_err.log
) else (
  echo    Server is running on port 5000
)

echo.
echo ============================================
echo  Setup finished.
echo  Next: power on the device and connect it to this WiFi
echo  (see DELIVERY_GUIDE.md, section "2. Device WiFi setup").
echo ============================================
pause
