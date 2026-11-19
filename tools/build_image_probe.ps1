param([ValidateSet('x86','x64','all')][string]$Arch='all')
$ErrorActionPreference='Stop'
$gccs=@{
  x86='D:\tools\winlibs-i686\toolchain\mingw32\bin\gcc.exe'
  x64=(Get-Command gcc -ErrorAction Stop).Source
}
$arches=if($Arch -eq 'all'){@('x86','x64')}else{@($Arch)}
foreach($a in $arches){
  $threadFlags=@();if($a -eq 'x86'){$threadFlags=@('-no-pthread','-Wl,--start-group,-Bstatic','-lgcc_eh','-lwinpthread','-Wl,-Bdynamic,--end-group')}
  $out="build\$a\image_probe.exe"
  New-Item -ItemType Directory -Force "build\$a" | Out-Null
  & $gccs[$a] -std=c11 -Os -flto -municode -fno-unwind-tables -fno-asynchronous-unwind-tables `
    -Iinclude -Ithird_party src\image.c src\face.c tests\image_probe.c `
    -o $out -static-libgcc @threadFlags '-Wl,--strip-all'
  if($LASTEXITCODE -ne 0){throw "$a image probe build failed"}
  "${a}: $((Get-Item $out).Length) bytes"
}
