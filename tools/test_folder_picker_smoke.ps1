param([Parameter(Mandatory=$true)][string]$BuildRoot,[switch]$UseCrinkler,[ValidateRange(0,120)][int]$MediaRuntimeSeconds=0)
$ErrorActionPreference='Stop'

Add-Type -TypeDefinition @'
using System;
using System.Text;
using System.Runtime.InteropServices;
public static class MySeeFolderDialogProbe {
    public delegate bool EnumWindowsProc(IntPtr hwnd, IntPtr lParam);
    [DllImport("user32.dll")] public static extern bool EnumWindows(EnumWindowsProc callback, IntPtr lParam);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetClassName(IntPtr hwnd, StringBuilder name, int maxCount);
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr hwnd, out uint processId);
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr hwnd, uint message, IntPtr wParam, IntPtr lParam);
    [DllImport("user32.dll")] public static extern bool PostThreadMessage(uint threadId, uint message, UIntPtr wParam, IntPtr lParam);
    [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr hwnd, int command);
    public static IntPtr FindDialog(uint wantedPid) {
        return FindWindow(wantedPid,"#32770");
    }
    public static IntPtr FindWindow(uint wantedPid, string wantedClass) {
        IntPtr found=IntPtr.Zero;
        EnumWindows(delegate(IntPtr hwnd, IntPtr unused) {
            uint pid;
            GetWindowThreadProcessId(hwnd, out pid);
            if(pid==wantedPid) {
                StringBuilder name=new StringBuilder(64);
                GetClassName(hwnd,name,name.Capacity);
                if(name.ToString()==wantedClass) { found=hwnd; return false; }
            }
            return true;
        },IntPtr.Zero);
        return found;
    }
    public static uint ThreadId(IntPtr hwnd) { uint pid; return GetWindowThreadProcessId(hwnd,out pid); }
    public static bool PostEscape(uint threadId) { return PostThreadMessage(threadId,0x0100,new UIntPtr(0x1B),IntPtr.Zero); }
}
'@

$runId=[guid]::NewGuid().ToString('N')
foreach($arch in @('x86','x64')) {
  $exe=if($arch -eq 'x86' -and $UseCrinkler){Join-Path $BuildRoot 'x86-crinkler\MySee.exe'}else{Join-Path $BuildRoot "$arch\MySee.exe"}
  if(-not(Test-Path -LiteralPath $exe)) { throw "Missing executable: $exe" }
  $emptyDir=Join-Path $env:TEMP "MySee-folder-picker-smoke-$runId-$arch"
  if(Test-Path -LiteralPath $emptyDir) { throw "Refusing to reuse existing test folder: $emptyDir" }
  New-Item -ItemType Directory -Path $emptyDir | Out-Null
  $process=$null
  try {
    $process=Start-Process -FilePath $exe -WorkingDirectory $emptyDir -WindowStyle Hidden -PassThru
    $dialog=[IntPtr]::Zero
    $deadline=[DateTime]::UtcNow.AddSeconds(8)
    while([DateTime]::UtcNow -lt $deadline -and -not $process.HasExited) {
      $dialog=[MySeeFolderDialogProbe]::FindDialog([uint32]$process.Id)
      if($dialog -ne [IntPtr]::Zero) { break }
      Start-Sleep -Milliseconds 100
      $process.Refresh()
    }
    if($dialog -eq [IntPtr]::Zero) { throw "$arch startup folder dialog was not created (process exited: $($process.HasExited))" }
    [void][MySeeFolderDialogProbe]::PostMessage($dialog,0x0010,[IntPtr]::Zero,[IntPtr]::Zero)
    if(-not $process.WaitForExit(5000)) { throw "$arch process did not exit after cancelling the startup dialog" }
    if($process.ExitCode -ne 0) { throw "$arch process exited with code $($process.ExitCode) after cancelling" }
    "PASS $arch startup with no images created the folder dialog and exited cleanly on cancel"
  }
  finally {
    if($process -and -not $process.HasExited) { Stop-Process -Id $process.Id -Force -ErrorAction SilentlyContinue }
    Remove-Item -LiteralPath $emptyDir -Force -ErrorAction SilentlyContinue
  }
}

if($MediaRuntimeSeconds -gt 0) {
  $exe=if($UseCrinkler){Join-Path $BuildRoot 'x86-crinkler\MySee.exe'}else{Join-Path $BuildRoot 'x86\MySee.exe'}
  $mediaDir=Join-Path (Split-Path $PSScriptRoot -Parent) 'tests\sample-set'
  $process=Start-Process -FilePath $exe -WorkingDirectory $mediaDir -WindowStyle Hidden -PassThru
  try {
    Start-Sleep -Seconds $MediaRuntimeSeconds
    $process.Refresh()
    if($process.HasExited) { throw "x86 media runtime smoke exited early with code $($process.ExitCode)" }
    "PASS x86 player remained alive for $MediaRuntimeSeconds seconds in the JPEG+MP4 sample directory"
  }
  finally {
    if(-not $process.HasExited) { Stop-Process -Id $process.Id -Force -ErrorAction SilentlyContinue }
  }
}

$sampleSource=Join-Path (Split-Path $PSScriptRoot -Parent) 'tests\sample-set\sample1.jpg'
foreach($arch in @('x86','x64')) {
  $exe=if($arch -eq 'x86' -and $UseCrinkler){Join-Path $BuildRoot 'x86-crinkler\MySee.exe'}else{Join-Path $BuildRoot "$arch\MySee.exe"}
  $mediaDir=Join-Path $env:TEMP "MySee-picker-menu-smoke-$runId-$arch"
  if(Test-Path -LiteralPath $mediaDir) { throw "Refusing to reuse existing test folder: $mediaDir" }
  New-Item -ItemType Directory -Path $mediaDir | Out-Null
  Copy-Item -LiteralPath $sampleSource -Destination (Join-Path $mediaDir 'sample1.jpg')
  $process=$null
  try {
    $process=Start-Process -FilePath $exe -WorkingDirectory $mediaDir -WindowStyle Hidden -PassThru
    $main=[IntPtr]::Zero
    $deadline=[DateTime]::UtcNow.AddSeconds(8)
    while([DateTime]::UtcNow -lt $deadline -and -not $process.HasExited) {
      $main=[MySeeFolderDialogProbe]::FindWindow([uint32]$process.Id,'MySeeFrame')
      if($main -ne [IntPtr]::Zero) { break }
      Start-Sleep -Milliseconds 100
      $process.Refresh()
    }
    if($main -eq [IntPtr]::Zero) { throw "$arch player window was not created for the L/right-click smoke test" }
    [void][MySeeFolderDialogProbe]::ShowWindow($main,0)
    [void][MySeeFolderDialogProbe]::PostMessage($main,0x0100,[IntPtr][char]'L',[IntPtr]1)
    $dialog=[IntPtr]::Zero
    $deadline=[DateTime]::UtcNow.AddSeconds(8)
    while([DateTime]::UtcNow -lt $deadline) {
      $dialog=[MySeeFolderDialogProbe]::FindDialog([uint32]$process.Id)
      if($dialog -ne [IntPtr]::Zero) { break }
      Start-Sleep -Milliseconds 100
    }
    if($dialog -eq [IntPtr]::Zero) { throw "$arch L key did not create a folder dialog" }
    [void][MySeeFolderDialogProbe]::PostMessage($dialog,0x0111,[IntPtr]1,[IntPtr]0)
    $dialogClosed=$false
    $deadline=[DateTime]::UtcNow.AddSeconds(5)
    while([DateTime]::UtcNow -lt $deadline) {
      if([MySeeFolderDialogProbe]::FindDialog([uint32]$process.Id) -eq [IntPtr]::Zero) { $dialogClosed=$true; break }
      Start-Sleep -Milliseconds 100
    }
    if(-not $dialogClosed) { throw "$arch L-key folder dialog did not close after accepting" }
    Start-Sleep -Milliseconds 200
    $process.Refresh()
    if($process.HasExited) { throw "$arch player exited (code $($process.ExitCode)) after accepting the L-key folder selection" }
    [void][MySeeFolderDialogProbe]::PostMessage($main,0x0205,[IntPtr]1,[IntPtr]0x00500050)
    $menu=[IntPtr]::Zero
    $deadline=[DateTime]::UtcNow.AddSeconds(5)
    while([DateTime]::UtcNow -lt $deadline) {
      $menu=[MySeeFolderDialogProbe]::FindWindow([uint32]$process.Id,'#32768')
      if($menu -ne [IntPtr]::Zero) { break }
      Start-Sleep -Milliseconds 100
    }
    if($menu -eq [IntPtr]::Zero) { throw "$arch right-click did not create a native popup menu" }
    [void][MySeeFolderDialogProbe]::PostEscape([MySeeFolderDialogProbe]::ThreadId($menu))
    $menuClosed=$false
    $deadline=[DateTime]::UtcNow.AddSeconds(3)
    while([DateTime]::UtcNow -lt $deadline) {
      if([MySeeFolderDialogProbe]::FindWindow([uint32]$process.Id,'#32768') -eq [IntPtr]::Zero) { $menuClosed=$true; break }
      Start-Sleep -Milliseconds 100
    }
    if(-not $menuClosed) { throw "$arch popup menu did not close after Escape" }
    if($process.HasExited) { throw "$arch player exited while closing the popup menu" }
    "PASS $arch L-key folder dialog accepted a folder and right-click popup menu opened and closed"
  }
  finally {
    if($process -and -not $process.HasExited) { Stop-Process -Id $process.Id -Force -ErrorAction SilentlyContinue }
    Remove-Item -LiteralPath (Join-Path $mediaDir 'sample1.jpg') -Force -ErrorAction SilentlyContinue
    Remove-Item -LiteralPath $mediaDir -Force -ErrorAction SilentlyContinue
  }
}
