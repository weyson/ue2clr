using System;
using System.Reflection;
using System.Runtime.Loader;

namespace ue2clr.Core.HotReload;

/// <summary>
/// 游戏逻辑程序集加载器（热重载核心）。
/// 每个游戏版本加载在一个「可卸载的 AssemblyLoadContext」中，
/// ue2clr.Core 自身留在默认上下文，跨版本稳定。
/// </summary>
public sealed class GameAssemblyLoader : AssemblyLoadContext
{
    private GameAssemblyLoader()
        : base(name: $"ue2clr.GameALC.{Guid.NewGuid():N}", isCollectible: true)
    {
    }

    /// <summary>当前活跃的游戏程序集（可能为 null）</summary>
    public Assembly? GameAssembly { get; private set; }

    /// <summary>加载游戏逻辑程序集到新 ALC</summary>
    public static GameAssemblyLoader Load(string assemblyPath)
    {
        var loader = new GameAssemblyLoader();
        loader.GameAssembly = loader.LoadFromAssemblyPath(assemblyPath);
        Console.WriteLine($"[ue2clr.HotReload] ALC '{loader.Name}' loaded: {assemblyPath}");
        return loader;
    }

    /// <summary>
    /// 按类型名在当前游戏程序集中解析 Actor 派生类型。
    /// 找不到时返回 null。
    /// </summary>
    public Type? ResolveActorType(string typeName)
    {
        if (GameAssembly == null) return null;

        // 先按全名，再按短名兜底
        return GameAssembly.GetType(typeName)
            ?? GameAssembly.GetTypes().FirstOrDefault(t => t.Name == typeName);
    }
}
