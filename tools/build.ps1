param([ValidateSet('x86','x64','all')][string]$Arch='all',[string]$OutputRoot='build')
$ErrorActionPreference='Stop'
$x86='D:\tools\winlibs-i686\toolchain\mingw32\bin\gcc.exe'
$x64=(Get-Command gcc -ErrorAction Stop).Source
$arches=if($Arch -eq 'all'){@('x86','x64')}else{@($Arch)}
foreach($a in $arches){
  $gcc=if($a -eq 'x86'){$x86}else{$x64}
  if(-not(Test-Path $gcc)){throw "Missing $a compiler: $gcc"}
  $out="$OutputRoot\$a\MySee.exe"
  $map=if($OutputRoot -eq 'build'){"reports\MySee-$a.map"}else{"$OutputRoot\$a\MySee.map"}
  New-Item -ItemType Directory -Force "$OutputRoot\$a",reports | Out-Null
  $threadFlags=@();if($a -eq 'x86'){$threadFlags=@('-no-pthread','-Wl,--start-group,-Bstatic','-lgcc_eh','-lwinpthread','-Wl,-Bdynamic,--end-group')}
  $runtimeFlag='-static-libgcc';if($a -eq 'x64'){$runtimeFlag='-static'}
  & $gcc -std=c11 -Os -flto -municode -mwindows -ffunction-sections -fdata-sections -fno-unwind-tables -fno-asynchronous-unwind-tables `
    -Iinclude -Isrc src\main.c src\image.c src\face.c src\gpu_video.c src\audio.c `
    -o $out '-Wl,--gc-sections' '-Wl,--strip-all' '-Wl,--no-insert-timestamp' `
    "-Wl,-Map,$map" $runtimeFlag @threadFlags -luser32 -lgdi32 -lshell32 -lole32 -lmfreadwrite -lmfplat -lmfuuid -ld3d11 -ldxgi -ldxguid -lwinmm
  if($LASTEXITCODE -ne 0){throw "$a build failed"}
  $file=Get-Item $out
  "${a}: $($file.Length) bytes ($([math]::Round($file.Length/1024,2)) KiB)"
}
if($Arch -ne 'x64'){
  & (Join-Path $PSScriptRoot 'build_crinkler.ps1') -OutputRoot $OutputRoot
}
