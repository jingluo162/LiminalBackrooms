$ErrorActionPreference = 'Stop'

$ProjectRoot = Split-Path -Parent $PSScriptRoot
$BuildDir = Join-Path $ProjectRoot 'build'

function Resolve-Tool([string]$CommandName, [string[]]$Candidates) {
    $Command = Get-Command $CommandName -ErrorAction SilentlyContinue
    if ($Command) {
        return $Command.Source
    }
    foreach ($Candidate in $Candidates) {
        if (Test-Path -LiteralPath $Candidate) {
            return $Candidate
        }
    }
    throw "找不到 $CommandName，请在 CLion Toolchains 中确认现有工具链路径。"
}

$CMake = Resolve-Tool 'cmake.exe' @(
    'D:\2anzhuang\clion\CLion 2025.1.1\bin\cmake\win\x64\bin\cmake.exe'
)
$Ninja = Resolve-Tool 'ninja.exe' @(
    'D:\2anzhuang\clion\CLion 2025.1.1\bin\ninja\win\x64\ninja.exe'
)
$Gcc = Resolve-Tool 'gcc.exe' @(
    'D:\1anzhuang\vscode\x86_64-8.1.0-release-posix-seh-rt_v6-rev0\mingw64\bin\gcc.exe'
)
$Gpp = Resolve-Tool 'g++.exe' @(
    'D:\1anzhuang\vscode\x86_64-8.1.0-release-posix-seh-rt_v6-rev0\mingw64\bin\g++.exe'
)

$ToolPaths = @(
    (Split-Path -Parent $Gpp),
    (Split-Path -Parent $CMake),
    (Split-Path -Parent $Ninja)
)
$env:Path = ($ToolPaths -join ';') + ';' + $env:Path

& $CMake -S $ProjectRoot -B $BuildDir -G Ninja `
    '-DCMAKE_BUILD_TYPE=Release' `
    "-DCMAKE_MAKE_PROGRAM=$Ninja" `
    "-DCMAKE_C_COMPILER=$Gcc" `
    "-DCMAKE_CXX_COMPILER=$Gpp"
if ($LASTEXITCODE -ne 0) { throw 'CMake 配置失败。' }

& $CMake --build $BuildDir --parallel
if ($LASTEXITCODE -ne 0) { throw '项目编译失败。' }

$Executable = Join-Path $BuildDir 'bin\LiminalBackrooms.exe'
if (-not (Test-Path -LiteralPath $Executable)) {
    throw "编译完成但未找到程序：$Executable"
}
Write-Host "编译成功：$Executable"

