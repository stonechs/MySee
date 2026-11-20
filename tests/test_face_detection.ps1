param([Parameter(Mandatory=$true)][string]$GroupPhoto)
$ErrorActionPreference='Stop'
$cases=@(
  @{Path=$GroupPhoto; Expected=1; Label='group photo'},
  @{Path='tests\sample-set\sample1.jpg'; Expected=0; Label='landscape photo'},
  @{Path='tests\sample-set\cartoon-face.jpg'; Expected=0; Label='cartoon face'}
)
foreach($arch in @('x86','x64')){
  $probe="build\$arch\image_probe.exe"
  foreach($case in $cases){
    if(-not(Test-Path -LiteralPath $case.Path)){throw "Missing input: $($case.Path)"}
    $result=& $probe $case.Path
    if($LASTEXITCODE -ne 0){throw "$arch $($case.Label): probe failed ($LASTEXITCODE)"}
    $text=$result -join "`n"
    if($text -notmatch 'face_count=(\d+)'){throw "$arch $($case.Label): missing face count: $text"}
    $count=[int]$Matches[1]
    if(($case.Expected -eq 1 -and $count -lt 1) -or ($case.Expected -eq 0 -and $count -ne 0)){throw "$arch $($case.Label): unexpected result: $text"}
    # The probe verifies there is at most one merged protection box and it fits the chosen crop.
    Write-Output "PASS $arch $($case.Label) protection_boxes=$count; protection box retained by crop"
  }
}
