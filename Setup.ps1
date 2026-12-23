#requires -Version 7.2
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Game,
    [Parameter(Mandatory)][string]$Vicerpf,
    [Parameter(Mandatory)][string]$Names,
    [string]$Runner,
    [string]$Zig,
    [string]$Output = (Join-Path $PSScriptRoot 'dist/Kingfisher'),
    [switch]$BuildOnly,
    [switch]$Grid,
    [switch]$UseSystemPython
)
$ErrorActionPreference = 'Stop'
if (-not $IsWindows -or -not [Environment]::Is64BitProcess) { throw 'Use Windows x64 and PowerShell 7.' }
if (-not $BuildOnly -and -not $Runner) { throw 'Supply -Runner for installation or use -BuildOnly.' }
function Invoke-KingfisherPython {
    & python -B @args
    if ($LASTEXITCODE) { throw "Python failed ($LASTEXITCODE). Read the message above." }
}
$Game = (Resolve-Path -LiteralPath $Game).Path
$Vicerpf = (Resolve-Path -LiteralPath $Vicerpf).Path
$Names = (Resolve-Path -LiteralPath $Names).Path
if ($Runner) { $Runner = (Resolve-Path -LiteralPath $Runner).Path }
if ($Zig) { $Zig = (Get-Command $Zig -CommandType Application).Source }
$Output = [IO.Path]::GetFullPath($Output, $PWD.Path)
if (Test-Path -LiteralPath $Output) { throw "Build folder exists. Reuse its manage.py or choose a fresh -Output path." }
$previousPath = $env:PATH
$previousEncoding = $env:PYTHONUTF8
Push-Location $PSScriptRoot
try {
    $env:PYTHONUTF8 = '1'
    Invoke-KingfisherPython -c "import sys,struct;sys.exit(0 if sys.version_info[:2] in [(3,11),(3,12)] and struct.calcsize('P')==8 else 'Use CPython 3.11 or 3.12 x64')"
    Invoke-KingfisherPython kingfisher/manage.py paths --game $Game --package $Output
    $extra = @()
    if ($Grid) { $extra += '--grid' }
    if (-not $BuildOnly) {
        Invoke-KingfisherPython kingfisher/manage.py doctor --runner $Runner --game $Game @extra
        if (Get-Process -Name 'vodka','game_scarlett_master' -ErrorAction SilentlyContinue) {
            throw 'First installation needs a closed game and runner. Use -BuildOnly to prepare files now.'
        }
    }
    if ((& $Vicerpf --version) -notmatch '0\.7\.0') { throw 'Expected vicerpf 0.7.0.' }
    if (-not $UseSystemPython) {
        if (-not (Test-Path -LiteralPath '.venv/Scripts/python.exe')) { Invoke-KingfisherPython -m venv .venv }
        $env:PATH = "$PSScriptRoot\.venv\Scripts;$previousPath"
        Invoke-KingfisherPython -m pip install --only-binary=:all: -r requirements.txt
        if (-not $Zig) {
            Invoke-KingfisherPython -m pip install --only-binary=:all: ziglang==0.14.1
            $Zig = "$PSScriptRoot\.venv\Lib\site-packages\ziglang\zig.exe"
        }
    }
    if (-not $Zig) { $Zig = (Get-Command zig -CommandType Application).Source }
    if ((& $Zig version) -ne '0.14.1') { throw 'Expected Zig 0.14.1.' }
    Invoke-KingfisherPython -c 'import numpy, scipy, PIL, numba'
    $dep = Join-Path $PSScriptRoot 'build/deps'
    $sdk = Join-Path $dep 'VISE-0.9.5'
    if (-not (Test-Path -LiteralPath $sdk)) {
        New-Item -ItemType Directory -Path $dep -Force | Out-Null
        $zip = Join-Path $dep 'VISE-0.9.5.zip'
        Invoke-WebRequest 'https://codeload.github.com/letilav0/VISE/zip/refs/tags/v0.9.5' -OutFile $zip
        if ((Get-FileHash -LiteralPath $zip).Hash -ne '6562E02775AC89F16F3AC8C1672C84085C98E1387BE8064C2C37AC1E124DD93A') {
            throw 'Unexpected VISE archive. Verify the release before installing.'
        }
        Expand-Archive -LiteralPath $zip -DestinationPath $dep
    }
    if (-not (Test-Path -LiteralPath "$sdk/plugins/vise-menu/src/scarlett_runtime.cpp")) {
        throw "Expected VISE 0.9.5 source tree under $sdk"
    }
    & ./kingfisher/build.ps1 -Game $Game -Vicerpf $Vicerpf -Names $Names -Zig $Zig -Output $Output
    if (-not $BuildOnly) {
        Invoke-KingfisherPython "$Output/manage.py" install --runner $Runner --game $Game @extra
        Invoke-KingfisherPython "$Output/manage.py" check --runner $Runner
        Write-Host 'Start the game. Open VISE > Extensions & Custom Menus > Grand Bird Watch.'
    }
} finally {
    Pop-Location
    $env:PATH = $previousPath
    $env:PYTHONUTF8 = $previousEncoding
}
