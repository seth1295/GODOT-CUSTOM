$ErrorActionPreference='Stop'
$R='D:\GROK\MaterialPhysicsLab';$QA=Join-Path $R 'qa';$E=Join-Path $R 'engine'
$host.UI.RawUI.WindowTitle='MaterialPhysicsLab | incremental baseline resume'
$m=New-Object System.Threading.Mutex($false,'Local\MPL_Island09_Editor_Baseline_Build')
try {
    try {$owned=$m.WaitOne(0)} catch [System.Threading.AbandonedMutexException] {$owned=$true}
    if(-not $owned){throw 'A resumed baseline build already owns this checkout.'}
    foreach($stop in @('STOP','STOP.txt','stop.request','cancel.request')) {
        if((Test-Path -LiteralPath (Join-Path $R $stop)) -or (Test-Path -LiteralPath (Join-Path $QA $stop))) {throw 'MaterialPhysicsLab stop marker exists.'}
    }
    if(Test-Path -LiteralPath "$QA\baseline-compile.exit"){throw 'Existing baseline receipt needs inspection; not overwriting.'}
    if((git -C $E rev-parse HEAD).Trim() -ne '5d4f0dbdf33bc019e39ab6d6b0b6a0a4785fb8a2'){throw 'Original baseline worktree changed.'}
    if((git -C $E branch --show-current).Trim() -ne 'feature/material-physics'){throw 'Wrong branch.'}
    $mark=[DateTime]::UtcNow.ToString('yyyyMMdd-HHmmss')
    $attempt=Join-Path $QA "baseline-resume-$mark.log"
    $env:TEMP=Join-Path $R 'temp';$env:TMP=$env:TEMP
    ("PID $PID; UTC $([DateTime]::UtcNow.ToString('o')); input $E; output $attempt; four compiler jobs")|Set-Content "$QA\baseline-resume-status.txt" -Encoding ASCII
    Write-Host "Incremental pinned editor build (four jobs). Scoping log to $attempt ; existing objects will be reused."
    Set-Location -LiteralPath $E
    $args=@('-m','SCons','platform=windows','arch=x86_64','target=editor','d3d12=no','accesskit=no','optimize=speed','debug_symbols=no','module_mono_enabled=yes','-j4')
    # Keep a dated attempt log without modifying the original interrupted log.
    $ErrorActionPreference='Continue'
    python @args 2>&1 | Tee-Object -FilePath $attempt
    $result=$LASTEXITCODE
    $ErrorActionPreference='Stop'
    $result|Set-Content -LiteralPath "$attempt.exit" -Encoding ASCII
    if($result -ne 0){throw "Resume did not pass (exit $result); kept attempt receipt, never released the original verification gate."}
    if(-not(Test-Path -LiteralPath "$E\bin\godot.windows.editor.x86_64.mono.exe")){throw 'Expected .NET editor binary missing despite successful build command.'}
    $tempReceipt=Join-Path $QA "baseline-compile-$mark.receipt"
    $result|Set-Content -LiteralPath $tempReceipt -Encoding ASCII
    Move-Item -LiteralPath $tempReceipt -Destination "$QA\baseline-compile.exit"
    Write-Host 'Found pinned baseline editor. Released the waiting inherited-functionality verification gate.'
} finally {
    if($owned){$m.ReleaseMutex()}
    $m.Dispose()
}