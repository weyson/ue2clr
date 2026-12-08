using System;
using System.Collections.Generic;
using System.Reflection;
using ue2clr.Core.HotReload;

namespace ue2clr.Core.HotReload;

/// <summary>
/// 热重载管理器（托管侧）。
/// 协调游戏程序集的 ALC 卸载/加载，并维护类型注册表。
/// </summary>
public static class HotReloadManager
{
    /// <summary>当前活跃的游戏 ALC（null = 未加载）</summary>
    private static GameAssemblyLoader? s_loader;

    /// <summary>
    /// 句柄 -> Actor 实例 注册表。
    /// 热重载时会清空并由 C++ 侧通知重建。
    /// </summary>
    private static readonly Dictionary<int, Actor> s_actors = new();

    /// <summary>
    /// 热重载入口：由 C++ HotReloadManager 调用。
    /// 步骤：卸载旧 ALC → 清空实例注册表 → 加载新 ALC。
    /// </summary>
    /// <param name="assemblyPath">新游戏程序集绝对路径</param>
    public static void ReloadGameAssembly(string assemblyPath)
    {
        Console.WriteLine($"[ue2clr.HotReload] === Reload begin: {assemblyPath} ===");

        // 1. 清空实例注册表（C++ 侧已在 begin_reload 中解除所有生命周期回调）
        s_actors.Clear();

        // 2. 卸载旧 ALC
        if (s_loader != null)
        {
            try
            {
                s_loader.Unload();
                s_loader = null;
                Console.WriteLine("[ue2clr.HotReload] old ALC unloaded");
            }
            catch (Exception ex)
            {
                Console.WriteLine($"[ue2clr.HotReload] unload failed: {ex.Message}");
            }
        }

        // 3. 强制 GC，确保旧 ALC 真正回收
        GC.Collect();
        GC.WaitForPendingFinalizers();

        // 4. 加载新 ALC
        try
        {
            s_loader = GameAssemblyLoader.Load(assemblyPath);
            Console.WriteLine("[ue2clr.HotReload] new ALC loaded");
        }
        catch (Exception ex)
        {
            Console.WriteLine($"[ue2clr.HotReload] load failed: {ex.Message}");
            s_loader = null;
        }

        Console.WriteLine("[ue2clr.HotReload] === Reload end ===");
    }

    /// <summary>
    /// 引擎侧未指定类名（或指定的是桥接基类名）时使用的默认示例类型。
    /// </summary>
    public const string DefaultActorType = "HybridActor";

    /// <summary>
    /// 按类型名创建 Actor 实例（由 ActorBinder 调用）。
    /// 找不到时回退到默认示例类型，保证链路始终可演示。
    /// </summary>
    public static Actor? CreateActor(string typeName)
    {
        if (s_loader == null)
        {
            Console.WriteLine($"[ue2clr.HotReload] no game ALC loaded, cannot create {typeName}");
            return null;
        }

        if (string.IsNullOrEmpty(typeName))
        {
            typeName = DefaultActorType;
        }

        Type? t = s_loader.ResolveActorType(typeName);

        // 引擎侧通常传 C++ 类名（如 AManagedActor / AMyPlayer_CSharp），
        // 与 C# 类型名不总是一致；解析失败时回退到默认示例类型。
        if (t == null && typeName != DefaultActorType)
        {
            Console.WriteLine($"[ue2clr.HotReload] type '{typeName}' not found, fallback to {DefaultActorType}");
            t = s_loader.ResolveActorType(DefaultActorType);
        }

        if (t == null)
        {
            Console.WriteLine($"[ue2clr.HotReload] type not found: {typeName}");
            return null;
        }

        if (!typeof(Actor).IsAssignableFrom(t))
        {
            Console.WriteLine($"[ue2clr.HotReload] {typeName} is not an Actor");
            return null;
        }

        return (Actor?)Activator.CreateInstance(t);
    }

    /// <summary>注册/获取实例</summary>
    public static void RegisterActor(int handle, Actor actor) => s_actors[handle] = actor;
    public static Actor? GetActor(int handle) => s_actors.TryGetValue(handle, out var a) ? a : null;
    public static void UnregisterActor(int handle) => s_actors.Remove(handle);
}
