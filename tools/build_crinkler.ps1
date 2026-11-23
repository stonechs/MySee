param([string]$OutputRoot='build',[ValidateRange(1,512)][int]$HashSize=32)
$ErrorActionPreference='Stop'

$repoRoot=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
if(-not [IO.Path]::IsPathRooted($OutputRoot)){$OutputRoot=Join-Path $repoRoot $OutputRoot}
$tool=Join-Path $PSScriptRoot 'crinkler-3.0b\crinkler.exe'
if(-not(Test-Path -LiteralPath $tool)){throw "Crinkler executable not found: $tool"}

$vswhere='C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe'
if(-not(Test-Path -LiteralPath $vswhere)){throw 'Visual Studio Installer vswhere.exe is required for the Crinkler x86 build.'}
$vsInstall=(& $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath | Select-Object -First 1)
if(-not $vsInstall){throw 'Visual Studio 2022 C++ x86/x64 build tools were not found.'}
$vsDevCmd=Join-Path $vsInstall 'Common7\Tools\VsDevCmd.bat'
if(-not(Test-Path -LiteralPath $vsDevCmd)){throw "VsDevCmd.bat not found: $vsDevCmd"}

$msvcRoot=Join-Path $vsInstall 'VC\Tools\MSVC'
$msvcVersion=Get-ChildItem -LiteralPath $msvcRoot -Directory | ForEach-Object {try{[pscustomobject]@{Path=$_.FullName;Version=[version]$_.Name}}catch{}} | Sort-Object Version -Descending | Select-Object -First 1
if(-not $msvcVersion){throw "MSVC libraries not found under $msvcRoot"}
$cRuntime=Join-Path $msvcVersion.Path 'lib\x86\libcmt.lib'
if(-not(Test-Path -LiteralPath $cRuntime)){throw "MSVC static C runtime not found: $cRuntime"}

$sdkRoots=@("${env:ProgramFiles(x86)}\Windows Kits\10\Lib", "$env:ProgramFiles\Windows Kits\10\Lib") | Where-Object {Test-Path -LiteralPath $_}
$sdk=foreach($root in $sdkRoots){Get-ChildItem -LiteralPath $root -Directory | ForEach-Object {try{$v=[version]$_.Name;if((Test-Path (Join-Path $_.FullName 'um\x86\mfreadwrite.lib')) -and (Test-Path (Join-Path $_.FullName 'um\x86\d3d11.lib'))){[pscustomobject]@{Path=$_.FullName;Version=$v}}}catch{}}}
$sdk=$sdk | Sort-Object Version -Descending | Select-Object -First 1
if(-not $sdk){throw 'Windows 10 SDK x86 import libraries for Media Foundation and D3D11 were not found.'}
$sdkLibDir=Join-Path $sdk.Path 'um\x86'
$systemLibraries=@('kernel32.lib','user32.lib','gdi32.lib','shell32.lib','ole32.lib','mfreadwrite.lib','mfplat.lib','mfuuid.lib','d3d11.lib','dxgi.lib','dxguid.lib','winmm.lib') | ForEach-Object {Join-Path $sdkLibDir $_}
foreach($lib in $systemLibraries){if(-not(Test-Path -LiteralPath $lib)){throw "Windows SDK library not found: $lib"}}

$outDir=Join-Path $OutputRoot 'x86-crinkler'
New-Item -ItemType Directory -Force $outDir | Out-Null
$tempRoot=[IO.Path]::GetTempPath()
$tempDir=Join-Path $tempRoot ('MySee-Crinkler-'+[guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory $tempDir | Out-Null
$compileCmd=Join-Path $tempDir 'compile.cmd'
$exe=Join-Path $tempDir 'MySee.exe'
$sources=@('src\main.c','src\image.c','src\face.c','src\gpu_video.c','src\audio.c',(Join-Path $PSScriptRoot 'crinkler_entry.c')) | ForEach-Object {if([IO.Path]::IsPathRooted($_)){ '"'+$_+'"' }else{'"'+(Join-Path $repoRoot $_)+'"'}}
# Crinkler 3.0b does not emit the PE TLS directory required by MSVC __declspec(thread).
# MySee never calls stb_image's thread-local configuration setters, so compile stb_image
# with process-global settings to avoid a startup/first-image TLS access violation.
$compileText=@"
@echo off
call "$vsDevCmd" -arch=x86 -host_arch=x64 >nul
if errorlevel 1 exit /b %errorlevel%
cd /d "$repoRoot"
if errorlevel 1 exit /b %errorlevel%
cl.exe /nologo /c /O1 /Gy /Gw /GS- /Zl /MT /DSTBI_NO_THREAD_LOCALS /TC /std:c11 /utf-8 /DUNICODE /D_UNICODE /D_CRT_SECURE_NO_WARNINGS /I"$repoRoot\include" /I"$repoRoot\src" /Fo"$tempDir\\" $($sources -join ' ')
exit /b %errorlevel%
"@
[IO.File]::WriteAllText($compileCmd,$compileText,[Text.Encoding]::ASCII)

try{
  & $env:ComSpec /d /c "`"$compileCmd`""
  if($LASTEXITCODE -ne 0){throw "MSVC x86 compile failed with exit code $LASTEXITCODE"}

  $objects=@('main.obj','image.obj','face.obj','gpu_video.obj','audio.obj','crinkler_entry.obj') | ForEach-Object {Join-Path $tempDir $_}
  foreach($obj in $objects){if(-not(Test-Path -LiteralPath $obj)){throw "MSVC object file missing: $obj"}}
  $argsForCrinkler=@(
    "/OUT:$exe",
    '/ENTRY:CrinklerEntry',
    '/SUBSYSTEM:WINDOWS',
    '/COMPMODE:SLOW',
    '/ORDERTRIES:10',
    "/HASHSIZE:$HashSize",
    '/HASHTRIES:100',
    '/TRANSFORM:CALLS',
    '/PRINT:IMPORTS',
    '/REPLACEDLL:ole32=combase',
    $cRuntime
  ) + $objects + $systemLibraries
  $log=Join-Path $tempDir 'crinkler.log'
  & $tool @argsForCrinkler *> $log
  $linkExit=$LASTEXITCODE
  Get-Content -LiteralPath $log
  if($linkExit -ne 0){throw "Crinkler link failed with exit code $linkExit"}
  if(-not(Test-Path -LiteralPath $exe)){throw 'Crinkler reported success but produced no executable.'}
  $target=Join-Path $outDir 'MySee.exe'
  Move-Item -LiteralPath $exe -Destination $target -Force
  $file=Get-Item -LiteralPath $target
  "x86-crinkler: $($file.Length) bytes ($([math]::Round($file.Length/1KB,2)) KiB)"
}finally{
  if(Test-Path -LiteralPath $tempDir){Remove-Item -LiteralPath $tempDir -Recurse -Force}
}
