@echo off
echo Building project for ESP32-C3 with ESP-IDF 5.2.3...

REM Set ESP-IDF environment (adjust path as needed)
REM call C:\Espressif\frameworks\esp-idf-v5.2.3\export.bat

REM Clean previous build
echo Cleaning previous build...
idf.py fullclean

REM Set target to ESP32-C3
echo Setting target to ESP32-C3...
idf.py set-target esp32c3

REM Configure project
echo Configuring project...
idf.py reconfigure

REM Build project
echo Building project...
idf.py build

if %ERRORLEVEL% EQU 0 (
    echo Build successful!
    echo Binary files are in build/ directory
) else (
    echo Build failed with error code %ERRORLEVEL%
)

pause
