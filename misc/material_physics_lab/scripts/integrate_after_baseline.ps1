param([string]$Root='D:\GROK\MaterialPhysicsLab',[switch]$WaitForBaseline)
$ErrorActionPreference='Stop'
$E=Join-Path $Root 'engine';$S=Join-Path $Root 'staging';$qa=Join-Path $Root 'qa'
$m=New-Object System.Threading.Mutex($false,'Local\MPL_Island09_EngineFoundation_Coordinator')
if(-not $m.WaitOne(0)){Write-Host 'Existing visible MaterialPhysics coordinator already owns this job';return}
("Verified running material coordinator PID "+$PID+" UTC "+[DateTime]::UtcNow.ToString('o'))|Set-Content -LiteralPath "$qa\coordinator.txt"
$head=(git -C $E rev-parse HEAD).Trim()
if($LASTEXITCODE -ne 0 -or $head -ne '5d4f0dbdf33bc019e39ab6d6b0b6a0a4785fb8a2'){throw "Unexpected starting head $head"}
if((git -C $E branch --show-current).Trim() -ne 'feature/material-physics'){throw 'wrong worktree'}
if($WaitForBaseline){while(!(Test-Path "$qa\baseline-compile.exit")){Start-Sleep -Seconds 15}}
if(!(Test-Path "$qa\baseline-compile.exit") -or [int](Get-Content "$qa\baseline-compile.exit") -ne 0){throw 'Baseline compile not successful'}
python "$S\scripts\build_verify.py" --root $Root --phase baseline
if($LASTEXITCODE){throw 'Inherited baseline validation failed; do not install module yet.'}
$mod=Join-Path $E 'modules\material_physics';$lab=Join-Path $E 'misc\material_physics_lab'
if((Test-Path -LiteralPath $mod) -or (Test-Path -LiteralPath $lab)){throw 'Unexpected pre-existing module/tool tree; inspect before writing.'}
New-Item -ItemType Directory -Path $mod,$lab -Force|Out-Null
Copy-Item -Path "$S\module\*" -Destination $mod -Recurse
foreach($n in @('demo','tests','scripts','docs')){Copy-Item -LiteralPath "$S\$n" -Destination $lab -Recurse}
git -C $E add -- modules/material_physics/material_domain.h modules/material_physics/material_domain.cpp modules/material_physics/material_archive.cpp modules/material_physics/material_pages.cpp modules/material_physics/material_journal.h modules/material_physics/material_journal.cpp misc/material_physics_lab/tests
if($LASTEXITCODE){throw 'failed to stage core'}
git -C $E commit -m "Implement conservative sparse material mechanics and crash-safe ownership journal"
if($LASTEXITCODE){throw 'core commit failed'}
git -C $E add -- modules/material_physics misc/material_physics_lab
if($LASTEXITCODE){throw 'failed to stage native integration'}
git -C $E commit -m "Connect geological mechanics to live editable voxels and add Windows integration lab"
if($LASTEXITCODE){throw 'second commit failed'}
git -C $E log -2 --format='%H %s' | Set-Content "$qa\feature-commits.txt"
python "$lab\scripts\build_verify.py" --root $Root --phase native
if($LASTEXITCODE){throw 'Native validation failed; inspect logs before packaging.'}
python "$lab\scripts\build_verify.py" --root $Root --phase package
if($LASTEXITCODE){throw 'Packaging/exports failed'}
Write-Host 'Completion gates: source + package + both exported C# smoke checks succeeded. See final handover for other evidence.'
