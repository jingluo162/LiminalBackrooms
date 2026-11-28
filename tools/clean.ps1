$ErrorActionPreference = 'Stop'
$ProjectRoot = [System.IO.Path]::GetFullPath((Split-Path -Parent $PSScriptRoot))
$BuildDir = [System.IO.Path]::GetFullPath((Join-Path $ProjectRoot 'build'))
$Expected = [System.IO.Path]::GetFullPath('D:\1schoolwork\计算机图形\LiminalBackrooms\build')

if ($BuildDir -ne $Expected -or -not $BuildDir.StartsWith($ProjectRoot, [System.StringComparison]::OrdinalIgnoreCase)) {
    throw "拒绝清理非预期目录：$BuildDir"
}
if (Test-Path -LiteralPath $BuildDir) {
    Remove-Item -LiteralPath $BuildDir -Recurse -Force
    Write-Host "已删除构建缓存：$BuildDir"
}

