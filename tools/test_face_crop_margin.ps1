param([ValidateSet('x86','x64','all')][string]$Arch='all')
$ErrorActionPreference='Stop'
$gccs=@{
  x86='D:\tools\winlibs-i686\toolchain\mingw32\bin\gcc.exe'
  x64=(Get-Command gcc -ErrorAction Stop).Source
}
$arches=if($Arch -eq 'all'){@('x86','x64')}else{@($Arch)}
foreach($a in $arches){
  $out="build\V1.1.2\$a\face_crop_margin_test.exe"
  New-Item -ItemType Directory -Force (Split-Path $out) | Out-Null
  & $gccs[$a] -std=c11 -O2 -DMYSEE_NO_FACE -Iinclude src\face.c tests\test_face_crop_margin.c -o $out
  if($LASTEXITCODE -ne 0){throw "$a face crop test build failed"}
  & $out
  if($LASTEXITCODE -ne 0){throw "$a face crop margin test failed ($LASTEXITCODE)"}
}
