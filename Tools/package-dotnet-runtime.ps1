# package-dotnet-runtime.ps1
# 把 .NET 8 运行时（便携式布局）打包进插件 <Plugin>/Runtime 目录，
# 使打包后的游戏在未安装 .NET 的目标机上也能运行（self-contained）。
#
# 用法：
#   pwsh -File Tools/package-dotnet-runtime.ps1
#   pwsh -File Tools/package-dotnet-runtime.ps1 -DotNetRoot "C:\Program Files\dotnet"
#
# 产物布局（与 DOTNET_ROOT 一致，get_hostfxr_path 可直接识别）：
#   <Plugin>/Runtime/dotnet.exe
#   <Plugin>/Runtime/host/fxr/<ver>/hostfxr.dll
#   <Plugin>/Runtime/shared/Microsoft.NETCore.App/<ver>/...

param(
    [string]$DotNetRoot = $env:DOTNET_ROOT,
    [string]$RuntimeMajor = "8."
)

$ErrorActionPreference = "Stop"

if ([string]::IsNullOrEmpty($DotNetRoot)) {
    $DotNetRoot = "C:\Program Files\dotnet"
}
if (-not (Test-Path $DotNetRoot)) {
    throw "未找到 .NET 根目录: $DotNetRoot（请安装 .NET 8 SDK 或设置 DOTNET_ROOT）"
}

# 脚本位于 <Plugin>/Tools，插件根目录为其父目录
$PluginRoot = Split-Path -Parent $PSScriptRoot
$DestRoot = Join-Path $PluginRoot "Runtime"

Write-Host "ue2clr: 打包 .NET 运行时"
Write-Host "  源:       $DotNetRoot"
Write-Host "  目标:     $DestRoot"
Write-Host "  运行时主版本: $RuntimeMajor"

# ---- 选择 .NET 8 共享框架版本（取最高的 8.x）----
$SharedRoot = Join-Path $DotNetRoot "shared\Microsoft.NETCore.App"
if (-not (Test-Path $SharedRoot)) {
    throw "未找到共享框架目录: $SharedRoot"
}
$SharedVer = Get-ChildItem -Path $SharedRoot -Directory |
    Where-Object { $_.Name.StartsWith($RuntimeMajor) } |
    Sort-Object { [version]$_.Name } -Descending |
    Select-Object -First 1
if (-not $SharedVer) {
    throw "未找到 .NET $RuntimeMajor 共享框架（$SharedRoot）"
}

# ---- 选择 hostfxr 版本：优先与目标主版本一致，否则取可用的最高版本 ----
# （hostfxr 向前兼容，可加载较旧的目标框架，如 hostfxr 11 托管 net8.0 应用）
$FxrRoot = Join-Path $DotNetRoot "host\fxr"
if (-not (Test-Path $FxrRoot)) {
    throw "未找到 host/fxr 目录: $FxrRoot"
}
$AllFxr = Get-ChildItem -Path $FxrRoot -Directory | Sort-Object { [version]$_.Name } -Descending
$FxrVer = $AllFxr | Where-Object { $_.Name.StartsWith($RuntimeMajor) } | Select-Object -First 1
if (-not $FxrVer) {
    $FxrVer = $AllFxr | Select-Object -First 1
}
if (-not $FxrVer) {
    throw "未找到可用的 hostfxr（$FxrRoot）"
}

Write-Host "  共享框架版本: $($SharedVer.Name)"
Write-Host "  hostfxr 版本: $($FxrVer.Name)"

# ---- 复制 ----
if (Test-Path $DestRoot) {
    Write-Host "  清理旧运行时: $DestRoot"
    Remove-Item -Recurse -Force $DestRoot
}
New-Item -ItemType Directory -Force -Path $DestRoot | Out-Null

# dotnet.exe（可选，但有助于部分解析路径）
$DotnetExe = Join-Path $DotNetRoot "dotnet.exe"
if (Test-Path $DotnetExe) {
    Copy-Item $DotnetExe -Destination $DestRoot -Force
}

# 先创建父目录，再把「带版本号的文件夹」整目录拷入，保留 <ver>/ 子目录结构：
#   Runtime/host/fxr/<ver>/hostfxr.dll
#   Runtime/shared/Microsoft.NETCore.App/<ver>/...
$FxrDestParent = Join-Path $DestRoot "host\fxr"
$SharedDestParent = Join-Path $DestRoot "shared\Microsoft.NETCore.App"
New-Item -ItemType Directory -Force -Path $FxrDestParent | Out-Null
New-Item -ItemType Directory -Force -Path $SharedDestParent | Out-Null

Copy-Item -Recurse -Force $FxrVer.FullName    $FxrDestParent
Copy-Item -Recurse -Force $SharedVer.FullName $SharedDestParent

$Size = (Get-ChildItem -Recurse -File $DestRoot | Measure-Object Length -Sum).Sum
$SizeMb = [math]::Round($Size / 1MB, 1)
Write-Host "ue2clr: 运行时打包完成，共 $SizeMb MB -> $DestRoot" -ForegroundColor Green
