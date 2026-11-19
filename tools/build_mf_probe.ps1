$ErrorActionPreference='Stop'
$gccs=@{
  x86='D:\tools\winlibs-i686\toolchain\mingw32\bin\gcc.exe'
  x64=(Get-Command gcc -ErrorAction Stop).Source
}
foreach($arch in @('x86','x64')){
  $out="build\$arch\mf_probe.exe"
  New-Item -ItemType Directory -Force "build\$arch" | Out-Null
  & $gccs[$arch] -std=c11 -Os -s -municode -ffunction-sections -fdata-sections `
    '-Wl,--gc-sections' '-Wl,--no-insert-timestamp' -static `
    tests\mf_probe.c -o $out -lmfreadwrite -lmfplat -lmfuuid -lole32
  if($LASTEXITCODE -ne 0){throw "$arch Media Foundation probe build failed"}
  $exe=Get-Item $out
  "$arch $($exe.Length) bytes"
}
