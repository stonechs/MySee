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
    if($text -notmatch "face_detected=$($case.Expected)\b"){throw "$arch $($case.Label): unexpected result: $text"}
    if($case.Expected -eq 1 -and $text -notmatch 'protected_crop_16x9=\d+,\d+,\d+,\d+'){throw "$arch $($case.Label): missing protected crop"}
    Write-Output "PASS $arch $($case.Label) face_detected=$($case.Expected)"
  }
}
