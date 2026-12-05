# Compila ed esegue i test della logica comune sul PC (serve g++ nel PATH).
$ErrorActionPreference = 'Stop'
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$src = Join-Path $here '..\src'
$out = Join-Path $env:TEMP 'segnafoto_tests.exe'
$files = @(Get-ChildItem (Join-Path $src '*.cpp')) + @(Get-ChildItem (Join-Path $here '*.cpp'))
& g++ -std=c++11 -Wall -Wextra -O1 -o $out $files.FullName
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& $out
exit $LASTEXITCODE
