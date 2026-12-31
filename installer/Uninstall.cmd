@echo off
setlocal
title Fast Track Ultra ASIO 0.1.0 - Uninstall
echo Fast Track Ultra ASIO 0.1.0 for Windows 11 x64
echo.
echo Close all audio applications before continuing.
echo Only the 0.1.0 ASIO driver will be removed. You can leave the device unplugged.
echo The USB driver and other ASIO registrations will stay in place.
echo.
"%SystemRoot%\System32\choice.exe" /C YN /M "Uninstall Fast Track Ultra ASIO 0.1.0"
if not "%errorlevel%"=="1" exit /b 1602
set "LOG=%TEMP%\FTU-ASIO-0.1.0-uninstall-%RANDOM%.log"
"%SystemRoot%\System32\msiexec.exe" /x "{4D3F4896-06F0-4602-9A23-91DEB925772B}" /qb /norestart /L*V "%LOG%"
set "RESULT=%errorlevel%"
echo.
if "%RESULT%"=="0" (
    echo Fast Track Ultra ASIO 0.1.0 was removed.
    echo The USB driver is unchanged.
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
