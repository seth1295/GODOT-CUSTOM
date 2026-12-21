$ErrorActionPreference='Stop'
$host.UI.RawUI.WindowTitle='MaterialPhysicsLab | parser smoke only'
$R='D:\GROK\MaterialPhysicsLab';$P="$R\qa\parser-smoke";$S="$R\staging"
$exe='D:\GROK\CARRIERTRAP\Godot_v4.8-stable_mono_win64\Godot_v4.8-stable_mono_win64_console.exe'
$dirs=@($P,"$P\addons\zylann.voxel","$P\.godot"); foreach($x in $dirs){New-Item -ItemType Directory -Path $x -Force|Out-Null}
Copy-Item -Path 'D:\GROK\NativeTerrainLab\demo\addons\zylann.voxel\*' -Destination "$P\addons\zylann.voxel" -Force -Recurse
foreach($n in @('lab.gd','mat_generator.gd','surface.gdshader')){Copy-Item -LiteralPath "$S\demo\$n" -Destination (Join-Path $P $n) -Force}
[IO.File]::WriteAllText("$P\.godot\extension_list.cfg","res://addons/zylann.voxel/voxel.gdextension")
@'
config_version=5
[application]
config/name="MaterialPhysicsLab parser smoke only"
[rendering]
renderer/rendering_method="gl_compatibility"
'@|Set-Content -LiteralPath "$P\project.godot" -Encoding ASCII
Write-Host 'Short read-only parse on the installed standard editor; not an inherited engine gate, no compilation.'
foreach($s in @('mat_generator.gd','lab.gd')){
 $date=[DateTime]::UtcNow.ToString('yyyyMMdd-HHmmss')
 $ErrorActionPreference='Continue'
 & $exe --headless --path $P --check-only --script "res://$s" 2>&1 | Tee-Object -FilePath "$P\$date-parser-$s.log"
 ("$s completed with rc "+$LASTEXITCODE)|Add-Content -LiteralPath "$P\result.txt"
 $ErrorActionPreference='Stop'
}
