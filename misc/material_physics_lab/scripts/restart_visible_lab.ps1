$ErrorActionPreference='Stop'
$R='D:\GROK\MaterialPhysicsLab';$QA=Join-Path $R 'qa';$S=Join-Path $R 'staging\scripts'
$tag=[DateTime]::UtcNow.ToString('yyyyMMdd-HHmmss')
foreach($f in @('bridge-launch.txt','coordinator.txt','baseline-resume-status.txt')) {
    $old=Join-Path $QA $f
    if(Test-Path -LiteralPath $old) { Copy-Item -LiteralPath $old -Destination (Join-Path $QA ($tag+'-before-'+$f)) -ErrorAction Stop }
}
("Approved visible restart UTC "+[DateTime]::UtcNow.ToString('o'))|Set-Content -LiteralPath (Join-Path $QA ('restart-'+$tag+'.txt')) -Encoding ASCII
$exe="$env:SystemRoot\System32\WindowsPowerShell\v1.0\powershell.exe"
$base=Start-Process -FilePath $exe -WindowStyle Normal -PassThru -ArgumentList "-NoLogo -NoExit -ExecutionPolicy Bypass -File $S\resume_visible_baseline.ps1"
$gate=Start-Process -FilePath $exe -WindowStyle Normal -PassThru -ArgumentList "-NoLogo -NoProfile -NoExit -ExecutionPolicy Bypass -File $S\integrate_after_baseline.ps1 -WaitForBaseline"
("Visible restart "+$tag+" baseline PID "+$base.Id+" verifier PID "+$gate.Id)|Add-Content -LiteralPath (Join-Path $QA ('restart-'+$tag+'.txt')) -Encoding ASCII
