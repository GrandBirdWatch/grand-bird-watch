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
