# Shared by Setup and CI. This SDK tree is a workspace build input.
$ErrorActionPreference = 'Stop'
$dep = Join-Path $PSScriptRoot '../build/deps'
$sdk = Join-Path $dep 'VISE-0.9.5'
if (-not (Test-Path -LiteralPath $sdk)) {
    New-Item -ItemType Directory -Path $dep -Force | Out-Null
    $zip = Join-Path $dep 'VISE-0.9.5.zip'
    $hash = '6562E02775AC89F16F3AC8C1672C84085C98E1387BE8064C2C37AC1E124DD93A'
    if (-not (Test-Path -LiteralPath $zip)) {
        Invoke-WebRequest 'https://codeload.github.com/letilav0/VISE/zip/refs/tags/v0.9.5' -OutFile $zip
    }
    if ((Get-FileHash -LiteralPath $zip).Hash -ne $hash) {
        throw 'Unexpected VISE source archive. Verify the download before extracting it.'
    }
    Expand-Archive -LiteralPath $zip -DestinationPath $dep
}
foreach ($file in 'plugins/vise-menu/src/scarlett_runtime.cpp','scripts/stream-anim/zcd_write.py','scripts/stream-anim/zcd_inspect.py') {
    if (-not (Test-Path -LiteralPath (Join-Path $sdk $file) -PathType Leaf)) {
        throw "Missing VISE 0.9.5 build input $file"
    }
}

# Bird ID uses nearby peds on 0.9.5 and optional pool snapshots on newer
# hosts. Only the script validator needs the 1.1.0 built-in signatures.
$validator = Join-Path $dep 'validate-luau-scripts-1.1.0.py'
if (-not (Test-Path -LiteralPath $validator)) {
    $uri = 'https://raw.githubusercontent.com/letilav0/VISE/e447e6cd609ea392f3ad6ba88ffd07c0f780cb84/scripts/validate-luau-scripts.py'
    Invoke-WebRequest -Uri $uri -OutFile $validator
}
if ((Get-FileHash -LiteralPath $validator).Hash -ne '192CDA7C51BAC8E2AC30DAF59CDF8A86B230D03B81C9F21F5D44C71972DE5D75') {
    throw 'Unexpected VISE 1.1.0 Luau validator. Verify the build input before use.'
}
