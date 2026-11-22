param(
  [ValidateSet('x86','x64','all')][string]$Arch='all',
  [Parameter(Mandatory=$true)][string]$Folder,
  [string]$OutputRoot='build\analysis\jpeg_decode_benchmark'
)
$ErrorActionPreference='Stop'
$compilers=@{
  x86='D:\tools\winlibs-i686\toolchain\mingw32\bin\gcc.exe'
  x64=(Get-Command gcc -ErrorAction Stop).Source
}
$arches=if($Arch -eq 'all'){@('x86','x64')}else{@($Arch)}
foreach($a in $arches){
  $gcc=$compilers[$a]
  if(-not(Test-Path $gcc)){throw "Missing $a compiler: $gcc"}
  $outDir=Join-Path $OutputRoot $a
  New-Item -ItemType Directory -Force $outDir | Out-Null
  $exe=Join-Path $outDir 'benchmark_jpeg_decode.exe'
  if($a -eq 'x86'){
    & $gcc -std=c11 -Os -municode -I src tests\benchmark_jpeg_decode.c -o $exe `
      -no-pthread '-Wl,--start-group,-Bstatic' -lgcc_eh -lwinpthread '-Wl,-Bdynamic,--end-group' `
      -static-libgcc -lole32 -lwindowscodecs
  }else{
    & $gcc -std=c11 -Os -municode -I src tests\benchmark_jpeg_decode.c -o $exe `
      -static-libgcc -lole32 -lwindowscodecs
  }
  if($LASTEXITCODE -ne 0){throw "$a benchmark build failed"}
  Write-Output "--- $a ---"
  & $exe $Folder
  if($LASTEXITCODE -ne 0){throw "$a benchmark failed with exit code $LASTEXITCODE"}
}
