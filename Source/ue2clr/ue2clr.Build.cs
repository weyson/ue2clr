// ue2clr UE 插件构建配置
// 目标：在 UE 插件内托管 .NET 8 CoreCLR

using UnrealBuildTool;
using System;
using System.IO;
using System.Linq;

public class ue2clr : ModuleRules
{
    public ue2clr(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        bEnableExceptions = true;

        PublicDependencyModuleNames.AddRange(new string[]
        {
            "Core",
            "CoreUObject",
            "Engine"
        });

        // ---- 定位 .NET hosting 原生文件 ----
        // nethost.lib / nethost.dll / *.h 位于:
        //   <DOTNET_ROOT>\packs\Microsoft.NETCore.App.Host.win-x64\<ver>\runtimes\win-x64\native
        string DotNetRoot = Environment.GetEnvironmentVariable("DOTNET_ROOT");
        if (string.IsNullOrEmpty(DotNetRoot))
        {
            DotNetRoot = @"C:\Program Files\dotnet";
        }

        string NativeDir = FindDotNetHostNativeDir(DotNetRoot);

        if (string.IsNullOrEmpty(NativeDir))
        {
            throw new BuildException(
                "ue2clr: 未找到 .NET hosting 原生文件(nethost.lib)。请安装 .NET 8 SDK，或设置 DOTNET_ROOT 环境变量。");
        }

        PublicIncludePaths.Add(NativeDir);
        PublicAdditionalLibraries.Add(Path.Combine(NativeDir, "nethost.lib"));

        // ---- 运行时依赖：确保原生文件与托管程序集随包分发 ----
        // 打包(Shipping/Development)后，运行时从 <Plugin>/Managed 与 <Plugin>/Binaries 加载，
        // 故这些文件必须标记为 NonUFS（不能打进 .pak，否则 CLR 无法从磁盘直接加载）。
        string PluginRoot = Path.GetFullPath(Path.Combine(ModuleDirectory, "..", ".."));

        // 1) nethost.dll：与模块二进制同目录
        StageIfExists(
            "$(PluginDir)/Binaries/Win64/nethost.dll",
            Path.Combine(NativeDir, "nethost.dll"));

        // 2) 托管程序集与运行时配置（编辑器内 / 打包后均从 <Plugin>/Managed 加载）
        string ManagedDir = Path.Combine(PluginRoot, "Managed");
        string[] ManagedFiles =
        {
            "ue2clr.Core.dll",
            "ue2clr.Core.pdb",
            "ue2clr.Core.runtimeconfig.json",
            "GameLogic.dll",
            "GameLogic.pdb",
        };
        foreach (string FileName in ManagedFiles)
        {
            StageIfExists(
                "$(PluginDir)/Managed/" + FileName,
                Path.Combine(ManagedDir, FileName));
        }

        // 3) 可选：随包 .NET 运行时（self-contained 模式）。
        //    若存在 <Plugin>/Runtime（便携式布局：host/fxr + shared，或扁平 hostfxr.dll），
        //    则视为自带运行时：Ue2clrClrHost 会在打包环境下优先使用它，目标机器无需预装 .NET。
        //    生成方式：pwsh -File Tools/package-dotnet-runtime.ps1
        string BundledRuntimeDir = Path.Combine(PluginRoot, "Runtime");
        if (Directory.Exists(BundledRuntimeDir))
        {
            int BundledCount = 0;
            foreach (string File in Directory.GetFiles(BundledRuntimeDir, "*", SearchOption.AllDirectories))
            {
                string Rel = File.Substring(PluginRoot.Length).TrimStart('\\', '/');
                RuntimeDependencies.Add("$(PluginDir)/" + Rel, File, StagedFileType.NonUFS);
                BundledCount++;
            }
            Console.WriteLine($"[ue2clr] 已登记随包 .NET 运行时 {BundledCount} 个文件: {BundledRuntimeDir}");
        }
    }

    /// <summary>存在才登记运行时依赖（避免 Managed 尚未编译时报错）。</summary>
    private void StageIfExists(string DestinationPath, string SourcePath)
    {
        if (File.Exists(SourcePath))
        {
            RuntimeDependencies.Add(DestinationPath, SourcePath, StagedFileType.NonUFS);
        }
        else
        {
            Console.WriteLine("[ue2clr] warning: 缺少运行时文件: " + SourcePath);
        }
    }

    /// <summary>
    /// 在 DOTNET_ROOT\packs 下查找 hosting 原生目录（含 nethost.lib）。
    /// 项目锁定 .NET 8，故优先选择 8.x 版本。
    /// </summary>
    private static string FindDotNetHostNativeDir(string DotNetRoot)
    {
        string PacksRoot = Path.Combine(DotNetRoot, "packs", "Microsoft.NETCore.App.Host.win-x64");
        if (!Directory.Exists(PacksRoot))
        {
            return string.Empty;
        }

        var Candidates = Directory.GetDirectories(PacksRoot)
            .Select(dir => new
            {
                NativeDir = Path.Combine(dir, "runtimes", "win-x64", "native"),
                Version = Path.GetFileName(dir)
            })
            .Where(x => File.Exists(Path.Combine(x.NativeDir, "nethost.lib"))
                     && File.Exists(Path.Combine(x.NativeDir, "nethost.h"))
                     && File.Exists(Path.Combine(x.NativeDir, "hostfxr.h")))
            // 8.x 优先，其次版本号倒序
            .OrderByDescending(x => x.Version.StartsWith("8.") ? 1 : 0)
            .ThenByDescending(x => x.Version)
            .ToList();

        return Candidates.Count > 0 ? Candidates[0].NativeDir : string.Empty;
    }
}
