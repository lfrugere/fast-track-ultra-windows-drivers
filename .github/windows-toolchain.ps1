$ErrorActionPreference = 'Stop'
$toolchain = '1.101.0-x86_64-pc-windows-gnu'
rustup toolchain install $toolchain --profile minimal --component rustfmt,clippy
if ($LASTEXITCODE) { throw 'Rust setup failed' }
"RUST_HOME=$(rustup run $toolchain rustc --print sysroot)" >> $env:GITHUB_ENV
$archive = Join-Path $env:RUNNER_TEMP 'mingw.zip'
curl.exe -fsSL --retry 3 -o $archive 'https://github.com/brechtsanders/winlibs_mingw/releases/download/16.2.0posix-23.1.3-14.0.0-ucrt-r3/winlibs-x86_64-posix-seh-gcc-16.2.0-mingw-w64ucrt-14.0.0-r3.zip'
if ($LASTEXITCODE -or (Get-FileHash $archive).Hash -ne '3c69305081e4a647144339a936244fcf7d3d9e558319e1ad7be2cd2886d4b6a1') {
  throw 'Unexpected MinGW download'
}
tar.exe -xf $archive -C $env:RUNNER_TEMP
if ($LASTEXITCODE) { throw 'MinGW extraction failed' }
"MINGW_HOME=$env:RUNNER_TEMP\mingw64" >> $env:GITHUB_ENV
