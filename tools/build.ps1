param(
    [Parameter(Mandatory)][string]$Game,
    [Parameter(Mandatory)][string]$Vicerpf,
    [Parameter(Mandatory)][string]$Names,
    [string]$Zig = "zig",
    [string]$Output = "$PSScriptRoot\..\dist\Grand-Bird-Watch"
)
$ErrorActionPreference = "Stop"
$env:PYTHONUTF8 = "1"
$Game = (Resolve-Path -LiteralPath $Game).Path
$Vicerpf = (Resolve-Path -LiteralPath $Vicerpf).Path
$Names = (Resolve-Path -LiteralPath $Names).Path
$Output = [IO.Path]::GetFullPath($Output)
if (Test-Path -LiteralPath $Output) { throw "Choose a new output directory to avoid replacing prior builds." }
$root = (Resolve-Path -LiteralPath "$PSScriptRoot\..").Path
$vise = Join-Path $root "build\deps\VISE-0.9.5"
# The validator silently omits the vise.* member check if its sibling SDK
# declarations are missing or unreadable. Check the pinned input up front.
$luauApi = Join-Path $vise 'sdk/luau/vise.d.luau'
if ((Get-FileHash -LiteralPath $luauApi).Hash -ne '45E0C19BDF05FE129C589AFE3D8A0BD1D3567820296FF665EBA5E748C6A25525') {
    throw 'Expected the original VISE 0.9.5 Luau declarations for strict script validation.'
}
$work = Join-Path $root "build\kingfisher"
$model = Join-Path $work "model"
$flock = Join-Path $work "flock"
$code = Join-Path $work "registry"
$pop = Join-Path $work "population"
$indexer = Join-Path $work "check_vfs.exe"
function Invoke-BirdBuildTool {
    param([string]$Program, [string[]]$ScriptArgs)
    & $Program @ScriptArgs
    if ($LASTEXITCODE -ne 0) {throw "$Program failed, status $LASTEXITCODE"}
}
Invoke-BirdBuildTool python @("-B", "$PSScriptRoot/manage.py", "paths", "--game", $Game, "--package", $Output)
Invoke-BirdBuildTool python @("-B", "$root/tests/regression.py")
New-Item -ItemType Directory -Path $work -Force | Out-Null
Invoke-BirdBuildTool $Zig @("c++", "-std=c++20", "-O1", "-I", "$vise\plugins\vise-vfs\src",
    "-I", "$vise\core\include", "-I", "$vise\sdk\include", "-I", "$vise/plugins/vise-textures/src",
    "$vise/plugins/vise-textures/src/dgtex.cpp", "$vise/plugins/vise-textures/src/planner.cpp",
    "$vise/plugins/vise-textures/src/pool_io.cpp", "$PSScriptRoot\check_vfs.cpp", "-o", $indexer)
Invoke-BirdBuildTool python @("-B","$PSScriptRoot/runtime/assets.py","--game",$Game,
    "--tool",$Vicerpf,"--names",$Names,"--sources-only")
Invoke-BirdBuildTool python @("-B","$PSScriptRoot\model\build_model.py","--game",$Game,
    "--vicerpf",$Vicerpf,"--names",$Names,"--out",$model)
Invoke-BirdBuildTool python @("-B","$PSScriptRoot/species/build_birds.py","--game",$Game,
    "--vicerpf",$Vicerpf,"--names",$Names,"--out",$flock)
Invoke-BirdBuildTool python @("-B","$PSScriptRoot/species/proportions.py","--source",$flock)
Invoke-BirdBuildTool python @("-B","$PSScriptRoot\registration.py","--game",$Game,
    "--tool",$Vicerpf,"--model",$model,"--out",$code)
Invoke-BirdBuildTool python @("-B","$PSScriptRoot\guide.py","--game",$Game,
    "--tool",$Vicerpf,"--names",$Names,"--out","$work\guide")
Invoke-BirdBuildTool python @("-B","$PSScriptRoot\population\build.py","--game",$Game,
    "--tool",$Vicerpf,"--names",$Names,"--images",$model,"--out",$pop)
Invoke-BirdBuildTool python @("-B","$PSScriptRoot\deploy.py","package","--code",$code,
    "--pop",$pop,"--guide","$work\guide","--package",$Output)
Invoke-BirdBuildTool python @("-B","$PSScriptRoot\verify_registration.py","--game",$Game,
    "--tool",$Vicerpf,"--loose","$Output\mods")
Invoke-BirdBuildTool python @("-B","$PSScriptRoot\check_colors.py","--game",$Game,"--mods","$Output\mods")
Invoke-BirdBuildTool $indexer @("$Output\mods", $Game)
New-Item -ItemType Directory -Path "$Output\preview" -Force | Out-Null
Copy-Item -LiteralPath "$model\crb_kingfisher_m_00.glb" -Destination "$Output\preview"
Copy-Item -LiteralPath "$model\crb_kingfisher_f_00.glb" -Destination "$Output\preview"
Copy-Item -Path "$model/perch-*.png" -Destination "$Output/preview"
Copy-Item -Path "$flock/*.glb","$flock/*.png" -Destination "$Output/preview"
foreach ($clip in (Get-Content -LiteralPath "$flock/motion-files.txt")) {
    Copy-Item -LiteralPath "$flock/packed/stream/$clip" -Destination "$Output/mods/stream/Kingfisher/addon"
}
& "$root/src/runtime/build.ps1" -Game $Game -Vicerpf $Vicerpf -Names $Names -Package $Output -Zig $Zig
Invoke-BirdBuildTool python @("-B","$PSScriptRoot/progress_card.py","--game",$Game,
    "--tool",$Vicerpf,"--names",$Names,"--out",$Output)
Invoke-BirdBuildTool python @("-I","-B","$vise/scripts/validate-luau-scripts-1.1.0.py","$Output/scripts",
    "--natives","$vise/profiles/natives.1.0.2.1.json","--patches","$vise/docs/ragetools-pr-patches.json",
    "--strict","--check")
Invoke-BirdBuildTool python @("-B","$PSScriptRoot/manage.py","package","--package",$Output)
