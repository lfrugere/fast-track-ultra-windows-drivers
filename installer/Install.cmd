@echo off
setlocal
title Fast Track Ultra ASIO 0.1.0 - Install
echo Fast Track Ultra ASIO 0.1.0 for Windows 11 x64
echo.
echo Close all audio applications before continuing.
echo Connect and power on your desktop Fast Track Ultra.
echo Already using libusbK on Interface 0? Skip Zadig.
echo If libusbK is missing, press N and read Installation.html first.
echo Download Zadig separately from https://zadig.akeo.ie/
echo Run it to install libusbK on Interface 0 only, then restart this setup.
echo Setup checks the USB driver and leaves it unchanged.
if not exist "%~dp0FTU-ASIO-x64.msi" (
    echo Extract the entire ZIP before starting setup.
    echo Press any key to close this window.
    pause >nul
    exit /b 1
)
echo The USB driver and other ASIO registrations will stay in place.
echo.
"%SystemRoot%\System32\choice.exe" /C YN /M "Install Fast Track Ultra ASIO 0.1.0"
if not "%errorlevel%"=="1" exit /b 1602
set "LOG=%TEMP%\FTU-ASIO-0.1.0-install-%RANDOM%.log"
"%SystemRoot%\System32\msiexec.exe" /i "%~dp0FTU-ASIO-x64.msi" /qb /norestart /L*V "%LOG%"
set "RESULT=%errorlevel%"
echo.
if "%RESULT%"=="0" (
    echo Installed. Open your audio app and select Fast Track Ultra ASIO 0.1.0.
    echo Choose 48000 Hz and 96 samples.
    echo Press any key to close this window.
    pause >nul
    exit /b 0
)
if "%RESULT%"=="3010" (
    echo Setup completed. Restart Windows when convenient to finish.
) else if "%RESULT%"=="1602" (
    echo Cancelled.
) else if "%RESULT%"=="1605" (
    echo Fast Track Ultra ASIO 0.1.0 is not installed.
) else (
    echo Setup could not finish. Error %RESULT%. See START-HERE.txt.
    echo Log: "%LOG%"
)
echo Press any key to close this window.
pause >nul
exit /b %RESULT%
