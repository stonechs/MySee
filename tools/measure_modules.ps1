param([ValidateSet('x86','x64','all')][string]$Arch='all')
$ErrorActionPreference='Stop'
$gccs=@{
  x86='D:\tools\winlibs-i686\toolchain\mingw32\bin\gcc.exe'
  x64=(Get-Command gcc -ErrorAction Stop).Source
}
$arches=if($Arch -eq 'all'){@('x86','x64')}else{@($Arch)}
foreach($arch in $arches){
  $gcc=$gccs[$arch];$outdir="work\measure\$arch";New-Item -ItemType Directory -Force $outdir | Out-Null
  $threadFlags=@();if($arch -eq 'x86'){$threadFlags=@('-no-pthread','-Wl,--start-group,-Bstatic','-lgcc_eh','-lwinpthread','-Wl,-Bdynamic,--end-group')}
  $runtimeFlag=if($arch -eq 'x64'){'-static'}else{'-static-libgcc'}
  $variants=@(
    @{Name='core';Defs=@('-DMYSEE_NO_MF','-DMYSEE_NO_FACE');Image='tests\image_stub.c';Mf=$false;Audio='tests\audio_stub.c'},
    @{Name='jpeg';Defs=@('-DMYSEE_NO_MF','-DMYSEE_NO_FACE');Image='src\image.c';Mf=$false;Audio='tests\audio_stub.c'},
    @{Name='jpeg_lbp';Defs=@('-DMYSEE_NO_MF');Image='src\image.c';Mf=$false;Audio='tests\audio_stub.c'},
    @{Name='full_noaudio';Defs=@();Image='src\image.c';Mf=$true;Audio='tests\audio_stub.c'},
    @{Name='full';Defs=@();Image='src\image.c';Mf=$true;Audio='src\audio.c'}
  )
  $results=@{}
  foreach($v in $variants){
    $out="$outdir\$($v.Name).exe"
    $args=@('-std=c11','-Os','-flto','-municode','-mwindows','-ffunction-sections','-fdata-sections','-fno-unwind-tables','-fno-asynchronous-unwind-tables')
    $args+=@('-Iinclude','-Ithird_party','-Isrc');$args+=$v.Defs
    $args+=@('src\main.c',$v.Image,'src\face.c',$v.Audio)
    if($v.Mf){$args+='src\gpu_video.c'}
    $args+=@('-o',$out,'-Wl,--gc-sections','-Wl,--strip-all','-Wl,--no-insert-timestamp',$runtimeFlag)
    $args+=$threadFlags;$args+=@('-luser32','-lgdi32','-lole32')
    if($v.Mf){$args+=@('-lmfreadwrite','-lmfplat','-lmfuuid','-ld3d11','-ldxgi','-ldxguid')}
    if($v.Name -eq 'full'){$args+='-lwinmm'}
    & $gcc @args
    if($LASTEXITCODE -ne 0){throw "$arch/$($v.Name) variant failed"}
    $results[$v.Name]=(Get-Item $out).Length
  }
  $core=[int]$results.core;$jpeg=[int]$results.jpeg;$lbp=[int]$results.jpeg_lbp
  $mf=[int]$results.full_noaudio;$full=[int]$results.full
  "$arch bytes: core=$core jpeg=$jpeg jpeg+lbp=$lbp video=$mf video+audio=$full"
  "$arch marginal bytes: JPEG=$($jpeg-$core) LBP(runtime+model)=$($lbp-$jpeg) MF+D3D=$($mf-$lbp) audio=$($full-$mf)"
}
