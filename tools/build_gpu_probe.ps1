param([ValidateSet('x86','x64','all')][string]$Arch='all')
$ErrorActionPreference='Stop'
$gccs=@{
  x86='D:\tools\winlibs-i686\toolchain\mingw32\bin\gcc.exe'
  x64=(Get-Command gcc -ErrorAction Stop).Source
}
$arches=if($Arch -eq 'all'){@('x86','x64')}else{@($Arch)}
foreach($a in $arches){
  $out="build\$a\gpu_mf_probe.exe"
  New-Item -ItemType Directory -Force "build\$a" | Out-Null
  & $gccs[$a] -std=c11 -Os -Iinclude src\gpu_video.c tests\gpu_mf_probe.c -o $out -static -lmfreadwrite -lmfplat -lmfuuid -lole32 -ld3d11 -ldxgi -ldxguid -luser32 -lgdi32
  if($LASTEXITCODE -ne 0){throw "$a GPU probe build failed"}
  "$a $((Get-Item $out).Length) bytes"
}
