using System;
using System.Runtime.InteropServices;
using ue2clr.Core.HotReload;

namespace ue2clr.Core;

/// <summary>
/// C# ↔ C++ 桥接入口（[UnmanagedCallersOnly] 静态方法）。
/// 实例注册表与创建逻辑已下沉到 HotReloadManager（支持 ALC 热重载）。
/// </summary>
public static class ActorBinder
{
    /// <summary>
    /// 由 C++ 调用：Actor 已创建。
    /// 第二个参数为 C++ 侧传入的类名（UTF8，可为 NULL），
    /// 托管侧据此创建对应的 C# 实例。
    /// </summary>
    [UnmanagedCallersOnly(EntryPoint = "Managed_ActorCreated")]
    public static void Managed_ActorCreated(int objHandle, IntPtr typeNamePtr)
    {
        // 热重载期间 C++ 会清空回调表，这里理论上不会被调用
        // 但兜底：若已有实例则跳过
        if (HotReloadManager.GetActor(objHandle) != null)
        {
            return;
        }

        string typeName = typeNamePtr != IntPtr.Zero
            ? Marshal.PtrToStringUTF8(typeNamePtr) ?? string.Empty
            : string.Empty;

        Actor? actor = HotReloadManager.CreateActor(typeName);
        if (actor == null)
        {
            Console.WriteLine($"[ue2clr.Core] ActorCreated handle={objHandle} -> create failed");
            return;
        }

        actor.OnCreated(objHandle);
        HotReloadManager.RegisterActor(objHandle, actor);
        Console.WriteLine($"[ue2clr.Core] ActorCreated handle={objHandle} -> {actor.GetType().Name}");
    }

    [UnmanagedCallersOnly(EntryPoint = "Managed_BeginPlay")]
    public static void Managed_BeginPlay(int objHandle)
    {
        HotReloadManager.GetActor(objHandle)?.BeginPlay();
    }

    [UnmanagedCallersOnly(EntryPoint = "Managed_Tick")]
    public static void Managed_Tick(int objHandle, float deltaSeconds)
    {
        HotReloadManager.GetActor(objHandle)?.Tick(deltaSeconds);
    }

    [UnmanagedCallersOnly(EntryPoint = "Managed_EndPlay")]
    public static void Managed_EndPlay(int objHandle)
    {
        Actor? actor = HotReloadManager.GetActor(objHandle);
        if (actor != null)
        {
            actor.EndPlay();
            HotReloadManager.UnregisterActor(objHandle);
            Console.WriteLine($"[ue2clr.Core] ActorEndPlay handle={objHandle}");
        }
    }

    /// <summary>
    /// 由 C++ 调用：把蓝图/C++ 的引擎钩子调用转发到 C# 实例方法。
    /// （对应 C++ 侧 ue2clr_native_call_managed → ue2clr::OnInvokeFunction）
    /// </summary>
    /// <param name="objHandle">C# 实例句柄</param>
    /// <param name="funcNamePtr">目标 C# 方法名（UTF8）</param>
    /// <param name="floatArg">参数（无参传 0）</param>
    /// <returns>方法返回值（float）</returns>
    [UnmanagedCallersOnly(EntryPoint = "Managed_InvokeFunction")]
    public static float Managed_InvokeFunction(int objHandle, IntPtr funcNamePtr, float floatArg)
    {
        Actor? actor = HotReloadManager.GetActor(objHandle);
        if (actor == null)
        {
            return 0f;
        }

        string methodName = funcNamePtr != IntPtr.Zero
            ? Marshal.PtrToStringUTF8(funcNamePtr) ?? string.Empty
            : string.Empty;

        return actor.InvokeManaged(methodName, floatArg);
    }

    /// <summary>
    /// 热重载入口：由 C++ HotReloadManager 调用。
    /// C++ 侧先解除所有生命周期回调（begin_reload），再调此方法。
    /// </summary>
    /// <param name="pathPtr">UTF8 字符串指针：新游戏程序集路径</param>
    [UnmanagedCallersOnly(EntryPoint = "Managed_ReloadGame")]
    public static void Managed_ReloadGame(IntPtr pathPtr)
    {
        string path = Marshal.PtrToStringUTF8(pathPtr) ?? "";
        HotReloadManager.ReloadGameAssembly(path);
    }
}
