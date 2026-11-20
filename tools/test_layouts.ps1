param([ValidateSet('x86','x64','all')][string]$Arch='all')
$ErrorActionPreference='Stop'
$gccs=@{
  x86='D:\tools\winlibs-i686\toolchain\mingw32\bin\gcc.exe'
  x64=(Get-Command gcc -ErrorAction Stop).Source
}
$arches=if($Arch -eq 'all'){@('x86','x64')}else{@($Arch)}
foreach($a in $arches){
  $exe="build\$a\layout_probe.exe"
  New-Item -ItemType Directory -Force "build\$a" | Out-Null
  & $gccs[$a] -std=c11 -Os -Iinclude tests\test_layouts.c -o $exe
  if($LASTEXITCODE -ne 0){throw "$a layout probe build failed"}
  & $exe
  if($LASTEXITCODE -ne 0){throw "$a layout probe failed"}
}
