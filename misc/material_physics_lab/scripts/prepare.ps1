param([string]$Root='D:\GROK\MaterialPhysicsLab',[string]$Feed='')
$ErrorActionPreference='Stop'
$E=Join-Path $Root 'engine'
$Lab=Join-Path $E 'misc\material_physics_lab'
$Demo=Join-Path $Root 'demo'
if(!(Test-Path -LiteralPath $Lab)){$Lab=Join-Path $Root 'staging'}
@('demo','qa','out','temp','nuget-packages','nuget-feed','dist','baseline-probe')|ForEach-Object {New-Item -ItemType Directory -Path (Join-Path $Root $_) -Force |Out-Null}
if(!$Feed){$Feed=Join-Path $Root 'nuget-feed'}
New-Item -ItemType Directory -Path $Feed -Force | Out-Null
$FeedXml=[Security.SecurityElement]::Escape($Feed)
Copy-Item -Path "$Lab\demo\*" -Destination $Demo -Recurse -Force
$preset=Join-Path $Demo 'export_presets.cfg'
$dist=(Join-Path $Root 'dist').Replace('\','/')
[IO.File]::WriteAllText($preset,[IO.File]::ReadAllText($preset).Replace('D:/GROK/MaterialPhysicsLab/dist',$dist))
Copy-Item -LiteralPath 'D:\GROK\GeologyLab\catalogue.json' -Destination "$Demo\catalogue.json" -Force
foreach($proj in @($Demo,(Join-Path $Root 'baseline-probe'))){
 $addon=Join-Path $proj 'addons\zylann.voxel'
 New-Item -ItemType Directory -Path $addon -Force|Out-Null
 Copy-Item -Path 'D:\GROK\NativeTerrainLab\demo\addons\zylann.voxel\*' -Destination $addon -Recurse -Force
 $g=Join-Path $proj '.godot'; New-Item -ItemType Directory -Path $g -Force|Out-Null
 [IO.File]::WriteAllText("$g\extension_list.cfg","res://addons/zylann.voxel/voxel.gdextension")
}
@'
config_version=5
[application]
config/name="MaterialPhysicsLab inherited baseline probe"
[rendering]
renderer/rendering_method="forward_plus"
'@ | Set-Content -LiteralPath "$Root\baseline-probe\project.godot" -Encoding ASCII
Copy-Item -LiteralPath "$Lab\scripts\inherited_probe.gd" -Destination "$Root\baseline-probe\inherited_probe.gd" -Force
@"
<configuration><packageSources><clear/><add key="local" value="$FeedXml" /><add key="nuget.org" value="https://api.nuget.org/v3/index.json"/></packageSources><packageSourceMapping><packageSource key="local"><package pattern="GodotSharp"/><package pattern="GodotSharpEditor"/><package pattern="Godot.NET.Sdk"/><package pattern="Godot.SourceGenerators"/></packageSource><packageSource key="nuget.org"><package pattern="*"/></packageSource></packageSourceMapping></configuration>
"@ | Set-Content -LiteralPath "$Demo\NuGet.Config" -Encoding UTF8

Copy-Item -LiteralPath "$Lab\scripts\Play MaterialPhysicsLab.cmd","$Lab\scripts\Play Island09 Materials.cmd" -Destination $Root -Force
