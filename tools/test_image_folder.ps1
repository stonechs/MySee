param([ValidateSet('x86','x64','all')][string]$Arch='all',[string]$Folder='test')
$ErrorActionPreference='Stop'
$gccs=@{
  x86='D:\tools\winlibs-i686\toolchain\mingw32\bin\gcc.exe'
  x64=(Get-Command gcc -ErrorAction Stop).Source
}
$arches=if($Arch -eq 'all'){@('x86','x64')}else{@($Arch)}
foreach($a in $arches){
  $out="build\V1.1.2\$a\image_folder_test.exe"
  New-Item -ItemType Directory -Force (Split-Path $out) | Out-Null
  $runtime=if($a -eq 'x64'){'-static'}else{'-static-libgcc'}
  $threadFlags=@();if($a -eq 'x86'){$threadFlags=@('-no-pthread','-Wl,--start-group,-Bstatic','-lgcc_eh','-lwinpthread','-Wl,-Bdynamic,--end-group')}
  & $gccs[$a] -std=c11 -O2 -municode -Iinclude -Ithird_party src\image.c src\face.c tests\test_image_folder.c -o $out $runtime @threadFlags '-Wl,--strip-all'
  if($LASTEXITCODE -ne 0){throw "$a image test build failed"}
  & $out (Resolve-Path $Folder).Path
  if($LASTEXITCODE -ne 0){throw "$a image folder test failed"}
}
