# smoke-test.ps1
# ue2clr 冒烟测试：不依赖 UE 工程，覆盖本地可控的四个层面：
#   1) 环境：dotnet / .NET 8 运行时
#   2) 构建：GameLogic + ue2clr.Core + 生成器
#   3) 契约：ue2clr.Core 关键类型与 [UnmanagedCallersOnly] 入口点
#   4) 生成器：hook 转发到 C#、call 走 InvokeFloat
#   5) 随包运行时：<Plugin>/Runtime 自洽（若存在）
#   6) 动态分发：Actor.InvokeManaged 反射分发真实可跑（临时控制台工程）
#
# 用法：
#   pwsh -File Tools/smoke-test.ps1
#   pwsh -File Tools/smoke-test.ps1 -SkipBuild          # 跳过构建，仅静态/契约检查
#   pwsh -File Tools/smoke-test.ps1 -SkipDynamic        # 跳过临时工程动态测试
# 退出码：0 = 全部通过（允许 SKIP），1 = 存在 FAIL。

param(
    [string]$Configuration = "Release",
    [switch]$SkipBuild,
    [switch]$SkipDynamic
)

$ErrorActionPreference = "Stop"
# 避免把原生程序（dotnet）的非零退出码当成异常抛出
$PSNativeCommandUseErrorActionPreference = $false

$PluginRoot   = Split-Path -Parent $PSScriptRoot
$ManagedDir   = Join-Path $PluginRoot "Managed"
$GeneratorDir = Join-Path $PluginRoot "Tools\BindingGenerator"
$GameLogicDir = Join-Path $PluginRoot "Managed\GameLogic"
$RuntimeDir   = Join-Path $PluginRoot "Runtime"

$script:Pass = 0
$script:Fail = 0
$script:Skip = 0
$script:Failures = @()

function Section([string]$Title) { Write-Host "`n== $Title ==" -ForegroundColor Cyan }

function Check([string]$Name, [scriptblock]$Test) {
    try {
        $r = & $Test
        if ($r -eq $false) { throw "断言返回 false" }
        $script:Pass++
        Write-Host "  [PASS] $Name" -ForegroundColor Green
    } catch {
        $script:Fail++
        $script:Failures += $Name
        Write-Host "  [FAIL] $Name -> $($_.Exception.Message)" -ForegroundColor Red
    }
}

function Skip([string]$Name, [string]$Reason) {
    $script:Skip++
    Write-Host "  [SKIP] $Name ($Reason)" -ForegroundColor Yellow
}

function Require-File([string]$Path) {
    if (-not (Test-Path $Path)) { throw "缺少文件: $Path" }
    return $true
}

Write-Host "ue2clr 冒烟测试  (Configuration=$Configuration)" -ForegroundColor White

# ---------------------------------------------------------------------------
Section "1. 环境"
# ---------------------------------------------------------------------------
Check "dotnet 可用" {
    $v = & dotnet --version 2>$null
    if (-not $v) { throw "dotnet 未安装或在 PATH 中不可用" }
    Write-Host "         dotnet $v"
    return $true
}

Check "已安装 .NET 8 运行时" {
    $runtimes = & dotnet --list-runtimes 2>$null
    if (-not ($runtimes -match "Microsoft\.NETCore\.App 8\.")) {
        throw "未找到 Microsoft.NETCore.App 8.x 运行时"
    }
    return $true
}

# ---------------------------------------------------------------------------
Section "2. 构建"
# ---------------------------------------------------------------------------
if ($SkipBuild) {
    Skip "构建 GameLogic / ue2clr.Core" "-SkipBuild"
    Skip "构建 BindingGenerator" "-SkipBuild"
} else {
    Check "构建 GameLogic / ue2clr.Core" {
        Push-Location $GameLogicDir
        try {
            & dotnet build -c $Configuration --nologo -v q 2>&1 | Out-Null
            if ($LASTEXITCODE -ne 0) { throw "dotnet build 失败（exit $LASTEXITCODE）" }
        } finally { Pop-Location }
        return $true
    }
    Check "构建 BindingGenerator" {
        Push-Location $GeneratorDir
        try {
            & dotnet build -c $Configuration --nologo -v q 2>&1 | Out-Null
            if ($LASTEXITCODE -ne 0) { throw "dotnet build 失败（exit $LASTEXITCODE）" }
        } finally { Pop-Location }
        return $true
    }
}

Check "托管产物齐全" {
    Require-File (Join-Path $ManagedDir "ue2clr.Core.dll")            | Out-Null
    Require-File (Join-Path $ManagedDir "GameLogic.dll")            | Out-Null
    Require-File (Join-Path $ManagedDir "ue2clr.Core.runtimeconfig.json") | Out-Null
    return $true
}

# ---------------------------------------------------------------------------
Section "3. 程序集契约（ue2clr.Core）"
# ---------------------------------------------------------------------------
$coreDll = Join-Path $ManagedDir "ue2clr.Core.dll"
$coreAsm = $null
try {
    $coreAsm = [System.Reflection.Assembly]::LoadFrom($coreDll)
} catch {
    Write-Host "  [FAIL] 无法加载 ue2clr.Core.dll -> $($_.Exception.Message)" -ForegroundColor Red
    $script:Fail++; $script:Failures += "加载 ue2clr.Core.dll"
}

if ($coreAsm) {
    Check "关键托管类型存在" {
        foreach ($tn in @("ue2clr.Core.Actor", "ue2clr.Core.ActorBinder", "ue2clr.Core.EngineApi", "ue2clr.Core.EntryPoint")) {
            if ($null -eq $coreAsm.GetType($tn)) { throw "缺少类型 $tn" }
        }
        return $true
    }

    Check "UnmanagedCallersOnly 入口点齐全" {
        $expected = @(
            "Managed_ActorCreated", "Managed_BeginPlay", "Managed_Tick",
            "Managed_EndPlay", "Managed_InvokeFunction", "Managed_ReloadGame"
        )
        $binder = $coreAsm.GetType("ue2clr.Core.ActorBinder")
        $found = @()
        foreach ($m in $binder.GetMethods([System.Reflection.BindingFlags]"Public,Static,Instance")) {
            foreach ($a in $m.GetCustomAttributes($true)) {
                if ($a -is [System.Runtime.InteropServices.UnmanagedCallersOnlyAttribute] -and $a.EntryPoint) {
                    $found += $a.EntryPoint
                }
            }
        }
        $missing = $expected | Where-Object { $found -notcontains $_ }
        if ($missing) { throw "缺少入口点: $($missing -join ', ')" }
        return $true
    }

    Check "Actor.InvokeManaged 存在" {
        $actor = $coreAsm.GetType("ue2clr.Core.Actor")
        if ($null -eq $actor.GetMethod("InvokeManaged")) { throw "缺少 Actor.InvokeManaged" }
        return $true
    }
}

# ---------------------------------------------------------------------------
Section "4. 生成器输出契约"
# ---------------------------------------------------------------------------
$genOut = Join-Path ([System.IO.Path]::GetTempPath()) ("ue2clr-gen-" + [Guid]::NewGuid().ToString("N"))
try {
    Push-Location $GeneratorDir
    try {
        & dotnet run -c $Configuration -- sample_reflection.json $genOut 2>&1 | Out-Null
        if ($LASTEXITCODE -ne 0) { throw "生成器运行失败（exit $LASTEXITCODE）" }
    } finally { Pop-Location }

    $playerCs   = Join-Path $genOut "GeneratedCSharp\AMyPlayer.g.cs"
    $playerCpp  = Join-Path $genOut "GeneratedCpp\AMyPlayer_CSharp.cpp"
    $spawnerCpp = Join-Path $genOut "GeneratedCpp\AEnemySpawner_CSharp.cpp"
    $spawnerH   = Join-Path $genOut "GeneratedCpp\AEnemySpawner_CSharp.h"

    Check "C# 钩子为 virtual 空实现" {
        Require-File $playerCs | Out-Null
        $t = Get-Content -Raw $playerCs
        if ($t -notmatch "public virtual float TakeDamage\(float amount\)") { throw "未生成 TakeDamage 钩子" }
        return $true
    }

    Check "C# 调用型函数走 InvokeFloat" {
        $t = Get-Content -Raw $playerCs
        if ($t -notmatch 'InvokeFloat\("RefreshStats"') { throw "RefreshStats 未走 InvokeFloat" }
        return $true
    }

    Check "C++ 钩子真实转发到 C#" {
        Require-File $playerCpp | Out-Null
        $t = Get-Content -Raw $playerCpp
        if ($t -notmatch 'ue2clr_native_call_managed\(ManagedHandle, "TakeDamage", amount\)') {
            throw "TakeDamage_CSharp 未转发到 C#"
        }
        if ($t -match "TODO: 转发到 C# 侧函数指针") { throw "仍存在旧的 TODO 转发占位" }
        return $true
    }

    Check "C++ 无参钩子转发（0.0f）" {
        Require-File $spawnerCpp | Out-Null
        $t = Get-Content -Raw $spawnerCpp
        if ($t -notmatch 'ue2clr_native_call_managed\(ManagedHandle, "SpawnEnemy", 0\.0f\)') {
            throw "SpawnEnemy_CSharp 未按无参形式转发"
        }
        return $true
    }

    Check "C++ 头文件暴露 UFUNCTION" {
        Require-File $spawnerH | Out-Null
        $t = Get-Content -Raw $spawnerH
        if ($t -notmatch "UFUNCTION\(BlueprintCallable") { throw "钩子未标记 BlueprintCallable" }
        if ($t -notmatch "SpawnEnemy_CSharp\(\)") { throw "缺少 SpawnEnemy_CSharp 声明" }
        return $true
    }
} finally {
    if (Test-Path $genOut) { Remove-Item -Recurse -Force $genOut -ErrorAction SilentlyContinue }
}

# ---------------------------------------------------------------------------
Section "5. 随包运行时（self-contained）"
# ---------------------------------------------------------------------------
$runtimeDotnet = Join-Path $RuntimeDir "dotnet.exe"
$runtimeFxr    = Join-Path $RuntimeDir "host\fxr"
if (Test-Path $runtimeDotnet) {
    Check "随包运行时自洽（可解析 8.x 框架）" {
        $out = & $runtimeDotnet --list-runtimes 2>&1
        if (-not ($out -match "Microsoft\.NETCore\.App 8\.")) {
            throw "包内运行时未列出 .NET 8 框架"
        }
        return $true
    }
    Check "host/fxr 含版本号子目录" {
        $vers = Get-ChildItem $runtimeFxr -Directory -ErrorAction SilentlyContinue |
                Where-Object { Test-Path (Join-Path $_.FullName "hostfxr.dll") }
        if (-not $vers) { throw "host/fxr 下缺少 <ver>/hostfxr.dll" }
        return $true
    }
} else {
    Skip "随包运行时自洽" "未检测到 Runtime/dotnet.exe，可运行 Tools/package-dotnet-runtime.ps1 生成"
}

# ---------------------------------------------------------------------------
Section "6. 动态分发（Actor.InvokeManaged）"
# ---------------------------------------------------------------------------
if ($SkipDynamic) {
    Skip "InvokeManaged 反射分发" "-SkipDynamic"
} else {
    $tmp = Join-Path ([System.IO.Path]::GetTempPath()) ("ue2clr-smoke-" + [Guid]::NewGuid().ToString("N"))
    New-Item -ItemType Directory -Force -Path $tmp | Out-Null
    try {
        $csproj = @"
<Project Sdk="Microsoft.NET.Sdk">
  <PropertyGroup>
    <OutputType>Exe</OutputType>
    <TargetFramework>net8.0</TargetFramework>
    <Nullable>enable</Nullable>
    <ImplicitUsings>enable</ImplicitUsings>
    <AssemblyName>Ue2clrSmoke</AssemblyName>
  </PropertyGroup>
  <ItemGroup>
    <Reference Include="ue2clr.Core">
      <HintPath>$ManagedDir\ue2clr.Core.dll</HintPath>
    </Reference>
  </ItemGroup>
</Project>
"@
        Set-Content -Path (Join-Path $tmp "Ue2clrSmoke.csproj") -Value $csproj -Encoding UTF8

        $program = @'
using System;
using ue2clr.Core;

// 测试用 Actor：需要一个 float 参数方法与一个无参方法，验证反射分发
public sealed class SmokeActor : Actor
{
    public float TakeDamage(float amount) => amount * 2f;
    public int Counter;
    public void Ping() => Counter++;
}

public static class Program
{
    public static int Main()
    {
        var a = new SmokeActor();

        float r1 = a.InvokeManaged("TakeDamage", 5f);   // 单 float 参数
        if (r1 != 10f) { Console.WriteLine($"FAIL float dispatch: {r1}"); return 1; }

        float r2 = a.InvokeManaged("Ping", 0f);         // 无参方法，返回值视为 0
        if (r2 != 0f || a.Counter != 1) { Console.WriteLine($"FAIL void dispatch: r={r2} c={a.Counter}"); return 1; }

        float r3 = a.InvokeManaged("NotExist", 1f);     // 不存在 -> 0
        if (r3 != 0f) { Console.WriteLine($"FAIL missing dispatch: {r3}"); return 1; }

        Console.WriteLine("DISPATCH_OK");
        return 0;
    }
}
'@
        Set-Content -Path (Join-Path $tmp "Program.cs") -Value $program -Encoding UTF8

        Check "InvokeManaged 反射分发正确" {
            Push-Location $tmp
            try {
                $out = & dotnet run -c $Configuration --nologo 2>&1
                $code = $LASTEXITCODE
            } finally { Pop-Location }
            if ($code -ne 0 -or -not ($out -match "DISPATCH_OK")) {
                throw "运行失败（exit $code）: $($out -join ' | ')"
            }
            return $true
        }
    } finally {
        Remove-Item -Recurse -Force $tmp -ErrorAction SilentlyContinue
    }
}

# ---------------------------------------------------------------------------
# 汇总
# ---------------------------------------------------------------------------
Write-Host "`n─────────────────────────────────────────" -ForegroundColor DarkGray
Write-Host ("结果: PASS={0}  FAIL={1}  SKIP={2}" -f $script:Pass, $script:Fail, $script:Skip)
if ($script:Fail -gt 0) {
    Write-Host "失败项:" -ForegroundColor Red
    $script:Failures | ForEach-Object { Write-Host "  - $_" -ForegroundColor Red }
    exit 1
}
Write-Host "冒烟测试通过 ✅" -ForegroundColor Green
exit 0
