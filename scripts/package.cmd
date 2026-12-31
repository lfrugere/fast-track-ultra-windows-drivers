@echo off
setlocal
pushd "%~dp0.." || exit /b 1
call scripts\check.cmd || goto failed
if exist ".local\env.cmd" call ".local\env.cmd"
if defined MINGW_HOME set "PATH=%MINGW_HOME%\bin;%PATH%"
if not exist "target\setup" mkdir "target\setup"
if not exist ".local\wix" mkdir ".local\wix"

rem Pin the portable build tools. No WiX installation on the developer PC.
set "WIXZIP=.local\wix314-binaries.zip"
if not exist "%WIXZIP%" (
    curl.exe -fsSL --retry 3 -o "%WIXZIP%.part" "https://github.com/wixtoolset/wix3/releases/download/wix3141rtm/wix314-binaries.zip" || goto failed
    move /y "%WIXZIP%.part" "%WIXZIP%" >nul || goto failed
)
certutil.exe -hashfile "%WIXZIP%" SHA256 | findstr /i /x /c:"6ac824e1642d6f7277d0ed7ea09411a508f6116ba6fae0aa5f2c7daa2ff43d31" >nul || goto failed
tar.exe -xf "%WIXZIP%" -C .local\wix || goto failed

set "FLAGS=-std=c++20 -Wall -Wextra -Werror -O2 -static"
set "LIBS=-lmsi -lsetupapi -lcfgmgr32 -lshell32 -lole32 -luuid -lbcrypt"
g++ %FLAGS% -shared installer\checks.cpp -o target\setup\checks.dll %LIBS% || goto failed
g++ %FLAGS% -municode tests\integration\setup.cpp -o target\setup\checks-test.exe %LIBS% || goto failed
target\setup\checks-test.exe || goto failed
.local\wix\candle.exe -arch x64 -nologo -out target\setup\driver.wixobj installer\driver.wxs || goto failed
.local\wix\light.exe -nologo -pdbout target\setup\driver.wixpdb -out target\setup\FTU-ASIO-x64.msi target\setup\driver.wixobj || goto failed
target\setup\checks-test.exe --package target\setup\FTU-ASIO-x64.msi || goto failed

rem List every packaged file. Never include a developer cache or USB binaries.
set "BUNDLE=dist\Fast-Track-Ultra-ASIO-0.1.0-x64.zip"
tar.exe -a -cf target\setup\source.zip Cargo.toml Cargo.lock LICENSE .gitattributes .gitignore ^
    src\libs\audio\Cargo.toml src\libs\audio\src\lib.rs src\libs\usb\Cargo.toml src\libs\usb\src\lib.rs src\libs\usb\ftu-discovery.h ^
    src\drivers\asio\engine\Cargo.toml src\drivers\asio\engine\src\lib.rs ^
    src\drivers\asio\adapter\driver.cpp src\drivers\asio\adapter\buffers.h ^
    src\drivers\asio\adapter\engine.h src\drivers\asio\adapter\ftu-timing.h ^
    scripts\check.cmd scripts\prepare-sdk.cmd scripts\sdk.sha256 scripts\package.cmd ^
    tests\integration\asio-host.cpp tests\integration\setup.cpp ^
    installer\Install.cmd installer\Uninstall.cmd installer\START-HERE.txt installer\checks.cpp ^
    installer\driver.wxs docs\build.md docs\installation.md docs\Installation.html docs\assets\fast-track-ultra.svg ^
    docs\LICENSE docs\references\open-source-projects.md || goto failed
copy /y .local\asio\LICENSE.txt target\setup\ASIO-SDK-LICENSE.txt >nul || goto failed
tar.exe -a -cf "%BUNDLE%" LICENSE -C installer START-HERE.txt Install.cmd Uninstall.cmd ^
    -C ..\docs Installation.html assets/fast-track-ultra.svg ^
    -C ..\target\setup FTU-ASIO-x64.msi ASIO-SDK-LICENSE.txt source.zip || goto failed
tar.exe -tf "%BUNDLE%" || goto failed
echo Package ready: %BUNDLE%
popd
exit /b 0

:failed
echo Packaging failed. Do not distribute any previous build. 1>&2
popd
exit /b 1
