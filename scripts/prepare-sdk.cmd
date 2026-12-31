@echo off
setlocal
set "SDK=.local\asio"
set "REVISION=496a0765b8bb9c26f764f22f9a9712a937177db2"
if not exist "%SDK%" mkdir "%SDK%"
if not exist scripts\sdk.sha256 exit /b 1
set "COUNT=0"
for /f "tokens=1,2" %%H in (scripts\sdk.sha256) do (
    call :verify "%%H" "%%I" || exit /b 1
    set /a COUNT+=1 >nul
)
if not "%COUNT%"=="4" exit /b 1
exit /b 0

:verify
set "FILE=%SDK%\%~2"
if not exist "%FILE%" (
    curl.exe -fsSL --retry 3 -o "%FILE%.part" "https://raw.githubusercontent.com/audiosdk/asio/%REVISION%/common/%~2" || exit /b 1
    certutil.exe -hashfile "%FILE%.part" SHA256 | findstr /i /x /c:"%~1" >nul || goto mismatch
    move /y "%FILE%.part" "%FILE%" >nul || exit /b 1
)
certutil.exe -hashfile "%FILE%" SHA256 | findstr /i /x /c:"%~1" >nul || goto mismatch
echo Verified %~2
exit /b 0

:mismatch
echo SDK checksum mismatch for %~2 1>&2
exit /b 1
