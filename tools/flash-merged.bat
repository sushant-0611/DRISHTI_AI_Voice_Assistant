@echo off
rem Offline flash of a MERGED XiaoZhi image for a classic ESP32 (30-pin DevKit).
rem Only use a file the builder marks as a complete/merged image, and check the
rem start address in the build details. Most merged images for ESP32 start at 0x0.
rem
rem Usage: tools\flash-merged.bat COM5 merged-binary.bin
setlocal
if "%~2"=="" goto usage

python -m pip install --quiet "esptool>=5,<6" || goto fail
python -m esptool --chip esp32 --port %~1 write-flash 0x0 "%~2" || goto fail

echo.
echo Done. Press EN/RST on the board.
exit /b 0

:usage
echo Usage: tools\flash-merged.bat COM5 merged-binary.bin
exit /b 1

:fail
echo.
echo Flash failed. Enter download mode (hold BOOT, tap EN/RST, release BOOT) and retry.
exit /b 1
