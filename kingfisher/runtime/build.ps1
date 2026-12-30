param([Parameter(Mandatory)][string]$Game, [Parameter(Mandatory)][string]$Vicerpf,
      [Parameter(Mandatory)][string]$Names, [Parameter(Mandatory)][string]$Package,
      [string]$Zig='zig')
$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot/../..").Path
$dep="$root/build/deps/VISE-0.9.5"
$work="$root/build/kf-runtime"
$package=(Resolve-Path -LiteralPath $Package).Path
function Invoke-KingfisherTool {
    param([string]$Exe,[string[]]$Options)
    & $Exe @Options
    if ($LASTEXITCODE) {throw "$Exe returned $LASTEXITCODE"}
}
Push-Location $root
try {
    New-Item -ItemType Directory -Path "$package/plugins",$work -Force | Out-Null
    Invoke-KingfisherTool python @('-B',"$PSScriptRoot/../flock.py","$work/species.inc")
    Copy-Item -LiteralPath "$root/build/kingfisher/flock/nightjar.inc" -Destination "$work/nightjar.inc" -Force
    foreach ($species in 'blackbird','nightheron') {
        Copy-Item -LiteralPath "$root/build/kingfisher/flock/$species.inc" -Destination "$work/$species.inc" -Force
    }
    $version = (Get-Content -LiteralPath "$root/VERSION" -Raw).Trim()
    if ($version -cnotmatch '^\d+\.\d+\.\d+(-[0-9A-Za-z.-]+)?$') { throw "Invalid project version in VERSION." }
    $versionHeader = "static constexpr char projectVersion[] = " + (ConvertTo-Json -InputObject $version -Compress) + ";"
    Set-Content -LiteralPath "$work/version.inc" -Encoding ascii -Value $versionHeader
    Invoke-KingfisherTool python @('-B',"$PSScriptRoot/catalog.py",'--game',$Game,
        '--tool',$Vicerpf,'--names',$Names,'--out',"$work/sparrow.inc")
    Invoke-KingfisherTool python @('-B',"$PSScriptRoot/../perch_sites.py",'--game',$Game,
        '--tool',$Vicerpf,'--names',$Names,'--out',"$work/perches.inc")
    New-Item -ItemType Directory -Path "$package/scripts" -Force | Out-Null
    Copy-Item -LiteralPath "$PSScriptRoot/../KingfisherPerches.luau" -Destination "$package/scripts" -Force
    Copy-Item -LiteralPath "$PSScriptRoot/../KingfisherPlumage.luau" -Destination "$package/scripts" -Force
    Copy-Item -LiteralPath "$PSScriptRoot/../KingfisherBirdID.luau" -Destination "$package/scripts" -Force
    New-Item -ItemType Directory -Path "$package/scripts/KingfisherGrid" -Force | Out-Null
    Copy-Item -LiteralPath "$PSScriptRoot/../phone/gbw_glyphs_18_f7539447.png" -Destination "$package/scripts/KingfisherGrid" -Force
    # Only the published C ABI is needed in the exception-free plugin.
    $header=Get-Content -Raw -LiteralPath "$dep/plugins/vise-menu/src/plugin_menu_registry.hpp"
    $start=$header.IndexOf('#define VISE_MENU_EXT_ABI_MAJOR')
    $end=$header.IndexOf('} vise_menu_ext_v1;')
    if ($start -lt 0 -or $end -le $start) {throw 'VISE menu extension ABI not found'}
    Set-Content -LiteralPath "$work/menu_abi.inc" -Encoding ascii -Value ($header.Substring($start,$end-$start)+'} vise_menu_ext_v1;')
    $phoneWork="$work/phone9"
    New-Item -ItemType Directory -Path $phoneWork -Force | Out-Null
    $phoneFlags=@('c++','-std=c++20','-I',"$dep/sdk/include",'-O2','-fno-rtti','-Wall','-Wextra','-Werror')
    Invoke-KingfisherTool $Zig ($phoneFlags+@('-I',$work,'-fno-exceptions','-shared',"$PSScriptRoot/../phone/GBWPhoneStandard.cpp",'-Wl,--gc-sections','-s','-o',"$phoneWork/GBWPhone8.dll"))
    Invoke-KingfisherTool $Zig ($phoneFlags+@('-isystem',"$dep/plugins/vise-menu/src","$PSScriptRoot/../phone/test_standard.cpp",'-o',"$phoneWork/test_menu.exe"))
    Copy-Item -LiteralPath "$phoneWork/test_menu.exe" -Destination "$phoneWork/vise-menu.asi" -Force
    Push-Location -LiteralPath $phoneWork
    try {
        Invoke-KingfisherTool python @('-B','-c','import subprocess,sys;subprocess.run([sys.argv[1]],check=True)',"$phoneWork/vise-menu.asi")
    } finally {Pop-Location}
    Copy-Item -LiteralPath "$phoneWork/GBWPhone8.dll" -Destination "$package/plugins/GBWPhone8.asi" -Force
    Invoke-KingfisherTool python @('-B',"$PSScriptRoot/../phone/build_home.py",'--standard','--zig',$Zig)
    Copy-Item -LiteralPath "$root/build/birdid/v15/standard/GBWHome15.asi" -Destination "$package/plugins/GBWHome15.asi" -Force
    Invoke-KingfisherTool python @('-B',"$PSScriptRoot/call.py",'--inc',"$work/call.inc",
        '--preview',"$package/preview/kingfisher-call.wav")
    Invoke-KingfisherTool python @('-B',"$PSScriptRoot/assets.py",'--game',$Game,'--tool',$Vicerpf,'--names',$Names,'--sources-only')
    Invoke-KingfisherTool python @('-B',"$PSScriptRoot/../motion/feed.py")
    Invoke-KingfisherTool python @('-B',"$PSScriptRoot/assets.py",'--game',$Game,'--tool',$Vicerpf,'--names',$Names,
        '--out',$package,'--inc',"$work/flight.inc",'--preview',"$package/preview")
    $flags=@('c++','-std=c++20','-I',"$dep/sdk/include",'-I',"$dep/plugins/vise-menu/src",'-I',$work)
    Invoke-KingfisherTool $Zig ($flags+@('-O1','-I',"$dep/core/include",'-I',"$dep/plugins/vise-vfs/src","$PSScriptRoot/check.cpp",'-o',"$work/check.exe"))
    Invoke-KingfisherTool "$work/check.exe" @("$package/mods")
    $flags+=@('-I',"$dep/core/include",'-luser32','-lole32')
    Invoke-KingfisherTool $Zig ($flags+@('-DKF_MENU_TEST','-O1',"$PSScriptRoot/test.cpp",'-o',"$work/test.exe"))
    Invoke-KingfisherTool "$work/test.exe" @()
    $flags+=@('-fno-exceptions','-fno-rtti')
    Invoke-KingfisherTool $Zig ($flags+@('-O1',"$PSScriptRoot/test_wild_sites.cpp",'-o',"$work/test_wild_sites.exe"))
    Invoke-KingfisherTool "$work/test_wild_sites.exe" @()
    Invoke-KingfisherTool $Zig ($flags+@('-O1',"$PSScriptRoot/test_perch.cpp",'-o',"$work/test_perch.exe"))
    Invoke-KingfisherTool "$work/test_perch.exe" @()
    # The upstream x64 task helper compiles its TLS reader to a stub outside
    # MSVC. Enable the same x64 intrinsics and SEH for Zig's Windows Clang.
    $source=Get-Content -Raw -LiteralPath "$dep/plugins/vise-menu/src/scarlett_runtime.cpp"
    $guard='#if defined(_MSC_VER) && defined(_M_X64)'
    if (-not $source.Contains($guard)) {throw 'Expected VISE 0.9.5 x64 task helper'}
    $source=$source.Replace($guard,'#if defined(_M_X64) || defined(__x86_64__)')
    $source=$source.Replace('#if defined(_MSC_VER)','#if defined(_MSC_VER) || defined(__clang__)')
    # Route the SDK's slot lookup through the same Vodka mapping for both
    # submission and result polling. Only modify the generated build copy.
    $lookup='return static_cast<int32_t>(slot);'
    if ($source.IndexOf($lookup) -lt 0 -or $source.IndexOf($lookup) -ne $source.LastIndexOf($lookup)) {
        throw 'Expected one VISE 0.9.5 title_tls_slot return'
    }
    $source=$source.Replace($lookup,'return ::kf::taskSlot(base,static_cast<int32_t>(slot));')
    $source="#include <cstdint>`nnamespace kf { int32_t taskSlot(uintptr_t,int32_t) noexcept; }`n"+$source
    $source+="`nnamespace kf { int32_t activeSlot(uintptr_t base) noexcept { return vise_menu::scarlett::title_tls_slot(base); } }`n"
    Set-Content -LiteralPath "$work/menu_spawn_seh.cpp" -Value $source -Encoding utf8NoBOM
    Invoke-KingfisherTool $Zig @('c++','-std=c++20','-I',"$dep/sdk/include",'-I',"$dep/plugins/vise-menu/src",
        '-O2','-fms-extensions','-ffunction-sections','-fdata-sections','-c',"$work/menu_spawn_seh.cpp",
        '-o',"$work/menu_spawn_seh.obj")
    Invoke-KingfisherTool $Zig ($flags+@('-O2','-shared',"$PSScriptRoot/Kingfisher.cpp","$work/menu_spawn_seh.obj",
        '-Wl,--gc-sections','-s','-o',"$work/Kingfisher.dll"))
    Copy-Item -LiteralPath "$dep/LICENSE" -Destination "$package/VISE-LICENSE.txt" -Force
    Copy-Item -LiteralPath "$work/Kingfisher.dll" -Destination "$package/plugins/Kingfisher.asi" -Force
    Invoke-KingfisherTool $Zig ($flags+@('-O1',"$PSScriptRoot/test_plugin.cpp",'-o',"$work/test_plugin.exe"))
    Invoke-KingfisherTool "$work/test_plugin.exe" @("$package/plugins/Kingfisher.asi")
    Invoke-KingfisherTool "$work/test_plugin.exe" @("$package/plugins/Kingfisher.asi", "--lmb")
} finally {Pop-Location}
