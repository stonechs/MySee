param(
  [ValidateSet('x86','x64','all')][string]$Arch='all',
  [string]$OutputRoot='build\tests\video_crop'
)
$ErrorActionPreference='Stop'
$gccs=@{
  x86='D:\tools\winlibs-i686\toolchain\mingw32\bin\gcc.exe'
  x64=(Get-Command gcc -ErrorAction Stop).Source
}
$arches=if($Arch -eq 'all'){@('x86','x64')}else{@($Arch)}
foreach($a in $arches){
  $dir=Join-Path $OutputRoot $a
  $exe=Join-Path $dir 'video_crop_test.exe'
  New-Item -ItemType Directory -Force $dir | Out-Null
  & $gccs[$a] -std=c11 -Os -Iinclude tests\test_video_crop.c -o $exe
  if($LASTEXITCODE -ne 0){throw "$a video crop test build failed"}
  & $exe
  if($LASTEXITCODE -ne 0){throw "$a video crop test failed"}
}
