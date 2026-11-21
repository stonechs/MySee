param(
  [ValidateSet('x86','x64','all')][string]$Arch='all',
  [string]$OutputRoot='build\V1.1.6'
)
$ErrorActionPreference='Stop'
$gccs=@{
  x86='D:\tools\winlibs-i686\toolchain\mingw32\bin\gcc.exe'
  x64=(Get-Command gcc -ErrorAction Stop).Source
}
$arches=if($Arch -eq 'all'){@('x86','x64')}else{@($Arch)}
foreach($a in $arches){
  $outDir=Join-Path $OutputRoot $a
  $exe=Join-Path $outDir 'stretchdibits_test.exe'
  New-Item -ItemType Directory -Force $outDir | Out-Null
  & $gccs[$a] -std=c11 -O2 -Wall -Wextra -o $exe tests\test_stretchdibits_y.c -lgdi32
  if($LASTEXITCODE -ne 0){throw "$a StretchDIBits probe build failed"}
  Write-Output "=== $a StretchDIBits probe ==="
  & $exe
  if($LASTEXITCODE -ne 0){throw "$a StretchDIBits probe failed ($LASTEXITCODE)"}
}
