$ErrorActionPreference = 'Stop'
$ProjectRoot = Split-Path -Parent $PSScriptRoot
& (Join-Path $PSScriptRoot 'build.ps1')
Set-Location -LiteralPath $ProjectRoot
& (Join-Path $ProjectRoot 'build\bin\LiminalBackrooms.exe')

