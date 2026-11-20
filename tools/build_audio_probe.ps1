param([ValidateSet('x86','x64','all')][string]$Arch='all')
$ErrorActionPreference='Stop'
$gccs=@{x86='D:\tools\winlibs-i686\toolchain\mingw32\bin\gcc.exe';x64=(Get-Command gcc -ErrorAction Stop).Source}
$arches=if($Arch -eq 'all'){@('x86','x64')}else{@($Arch)}
foreach($a in $arches){
  $exe="build\$a\audio_probe.exe"
  & $gccs[$a] -std=c11 -Os -DMYSEE_AUDIO_TEST -Iinclude -Ithird_party -Isrc tests\audio_probe.c -o $exe -lole32 -lmfreadwrite -lmfplat -lmfuuid -lwinmm
  if($LASTEXITCODE -ne 0){throw "$a audio probe build failed"}
}
