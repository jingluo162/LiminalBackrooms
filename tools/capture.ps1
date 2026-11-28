param(
    [uint32]$Seed = 20261128
)

$ErrorActionPreference = 'Stop'
$ProjectRoot = Split-Path -Parent $PSScriptRoot
$ScreenshotDir = Join-Path $ProjectRoot 'screenshots'

& (Join-Path $PSScriptRoot 'build.ps1')

Get-ChildItem -LiteralPath $ScreenshotDir -Filter 'scene_*.bmp' -File -ErrorAction SilentlyContinue |
    Remove-Item -Force
Get-ChildItem -LiteralPath $ScreenshotDir -Filter 'scene_*.png' -File -ErrorAction SilentlyContinue |
    Remove-Item -Force

Set-Location -LiteralPath $ProjectRoot
& (Join-Path $ProjectRoot 'build\bin\LiminalBackrooms.exe') --capture --seed $Seed
if ($LASTEXITCODE -ne 0) { throw '自动截图运行失败。' }

Add-Type -AssemblyName System.Drawing
Get-ChildItem -LiteralPath $ScreenshotDir -Filter 'scene_*.bmp' -File | ForEach-Object {
    $PngPath = [System.IO.Path]::ChangeExtension($_.FullName, '.png')
    $Bitmap = [System.Drawing.Bitmap]::FromFile($_.FullName)
    try {
        $Bitmap.Save($PngPath, [System.Drawing.Imaging.ImageFormat]::Png)
    }
    finally {
        $Bitmap.Dispose()
    }
    Remove-Item -LiteralPath $_.FullName -Force
}

$Count = (Get-ChildItem -LiteralPath $ScreenshotDir -Filter 'scene_*.png' -File).Count
if ($Count -lt 6) { throw "截图数量不足：$Count" }
Write-Host "已生成 $Count 张 PNG 场景截图。"

