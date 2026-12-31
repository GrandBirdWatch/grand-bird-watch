#requires -Version 7.2
[CmdletBinding()]
param(
    [switch]$Draft,
    [string]$Package,
    [string]$Tequila,
    [string]$PythonEmbed,
    [string]$Vicerpf
)
$ErrorActionPreference = 'Stop'
$options = @()
if ($Draft) { $options += '--draft' }
if ($Package) { $options += @('--package', $Package) }
if ($Tequila) { $options += @('--tequila', $Tequila) }
if ($PythonEmbed) { $options += @('--python-embed', $PythonEmbed) }
if ($Vicerpf) { $options += @('--vicerpf', $Vicerpf) }
& python -B -X utf8 "$PSScriptRoot/tools/package_release.py" @options
if ($LASTEXITCODE) { throw 'Grand Bird Watch packaging failed. Existing archives were preserved.' }
