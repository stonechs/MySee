param([Parameter(Mandatory=$true)][string]$BuildRoot)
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
    public static IntPtr FindDialog(uint wantedPid) {
        IntPtr found=IntPtr.Zero;
        EnumWindows(delegate(IntPtr hwnd, IntPtr unused) {
            uint pid;
            GetWindowThreadProcessId(hwnd, out pid);
            if(pid==wantedPid) {
                StringBuilder name=new StringBuilder(64);
                GetClassName(hwnd,name,name.Capacity);
                if(name.ToString()=="#32770") { found=hwnd; return false; }
            }
            return true;
        },IntPtr.Zero);
        return found;
    }
}
'@

foreach($arch in @('x86','x64')) {
  $exe=Join-Path $BuildRoot "$arch\MySee.exe"
  if(-not(Test-Path -LiteralPath $exe)) { throw "Missing executable: $exe" }
  $emptyDir=Join-Path $env:TEMP "MySee-folder-picker-smoke-$arch"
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
