@echo off
setlocal
pushd "%~dp0.." || exit /b 1
if not "%~1"=="" if not "%~1"=="--tests-only" goto failed
if exist ".local\env.cmd" call ".local\env.cmd"
if defined RUST_HOME set "PATH=%RUST_HOME%\bin;%PATH%"
if defined MINGW_HOME set "PATH=%MINGW_HOME%\bin;%PATH%"
if not exist "scripts\sdk.sha256" goto failed
set "CARGO_HOME=%CD%\.local\cargo"
set "CARGO_TARGET_DIR=%CD%\target"
set "CARGO_NET_OFFLINE=true"
set "CARGO_TARGET_X86_64_PC_WINDOWS_GNU_LINKER=gcc.exe"
set "CARGO_BUILD_TARGET=x86_64-pc-windows-gnu"

rustc -vV | findstr /b /c:"host: x86_64-pc-windows-gnu" >nul || goto missing
g++ -dumpmachine | findstr /b /c:"x86_64-w64-mingw32" >nul || goto missing
rustc --version || goto failed
g++ -dumpfullversion || goto failed
call scripts\prepare-sdk.cmd || goto failed

cargo fmt --all --check || goto failed
cargo test --workspace --locked || goto failed
cargo clippy --workspace --locked --all-targets -- -D warnings || goto failed

set "ADAPTER=src\drivers\asio\adapter"
set "FLAGS=-std=c++20 -O2 -Wall -Wextra -Werror -Wno-cast-function-type -static -I.local\asio -I%ADAPTER%"
set "ADAPTER_LIBS=-lsetupapi -lole32 -lcfgmgr32 -lwinmm -luuid"
if "%~1"=="--tests-only" goto tests

cargo build --locked --release -p ftu-asio-engine || goto failed
if not exist dist mkdir dist
g++ %FLAGS% -shared "%ADAPTER%\driver.cpp" -o dist\ftu-asio.dll %ADAPTER_LIBS% || goto failed
g++ %FLAGS% tests\integration\asio-host.cpp -o dist\ftu-asio-test.exe -luuid || goto failed
copy /y "target\%CARGO_BUILD_TARGET%\release\ftu_asio_engine.dll" "dist\ftu-asio-engine.dll" >nul || goto failed
objdump -p dist\ftu-asio-engine.dll >target\engine.txt || goto failed
findstr /i /c:"DLL Name: libusbK.dll" target\engine.txt || goto failed
findstr /c:"ftu_asio_run_v1" target\engine.txt || goto failed
objdump -p dist\ftu-asio.dll >target\adapter.txt || goto failed
findstr /c:"DllGetClassObject" target\adapter.txt || goto failed
findstr /c:"DllCanUnloadNow" target\adapter.txt || goto failed
dist\ftu-asio-test.exe || goto failed
popd
exit /b 0

:tests
rem Link the adapter into the host test. Do not build or load release DLLs.
if not exist target\tests mkdir target\tests
g++ %FLAGS% -DFTU_INLINE_TEST tests\integration\asio-host.cpp "%ADAPTER%\driver.cpp" -o target\tests\asio-host.exe %ADAPTER_LIBS% || goto failed
target\tests\asio-host.exe || goto failed
g++ %FLAGS% -municode tests\integration\setup.cpp -o target\tests\setup.exe -lmsi -lsetupapi -lcfgmgr32 -lshell32 -lole32 -luuid -lbcrypt || goto failed
target\tests\setup.exe || goto failed
popd
exit /b 0

:missing
echo Set RUST_HOME and MINGW_HOME to the x64 GNU toolchain roots. See docs\build.md. 1>&2
:failed
popd
exit /b 1
