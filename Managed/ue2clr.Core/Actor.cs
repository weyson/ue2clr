using System;
using System.Reflection;
using ue2clr.Core.Native;

namespace ue2clr.Core;

/// <summary>
/// 托管侧 Actor 基类。
/// 所有 C# 游戏逻辑类继承此类，对应 UE 侧的 AManagedActor / 生成的 C++ 胶水类。
/// </summary>
public abstract class Actor
{
    /// <summary>由 C++ 侧传入的对象句柄（AManagedActor 指针的 int 表示）</summary>
    public int Handle { get; internal set; }

    /// <summary>
    /// 原生 UObject 指针（IntPtr）。
    /// 由 OnCreated 时通过 ue2clr_native_find_object 解析得到，
    /// 供生成的 Glue 属性/方法直接调用 NativeBridge。
    /// </summary>
    protected IntPtr NativeObject { get; private set; }

    /// <summary>对应 UE Actor 被创建时调用（由 ActorBinder 转发）</summary>
    public virtual void OnCreated(int handle)
    {
        Handle = handle;
        // 反查原生对象指针，建立 C# → C++ 通道
        NativeObject = Ue2clrNative.ue2clr_native_find_object(handle);
    }

    /// <summary>UE BeginPlay</summary>
    public virtual void BeginPlay() { }

    /// <summary>UE Tick</summary>
    /// <param name="deltaSeconds">帧间隔（秒）</param>
    public virtual void Tick(float deltaSeconds) { }

    /// <summary>UE EndPlay</summary>
    public virtual void EndPlay() { }

    // ---- 供生成的 Glue 代码使用的类型化属性访问器 ----
    protected float GetFloat(string propName)
        => Ue2clrNative.ue2clr_native_get_float(NativeObject, Ue2clrNative.ToUtf8Z(propName));

    protected void SetFloat(string propName, float value)
        => Ue2clrNative.ue2clr_native_set_float(NativeObject, Ue2clrNative.ToUtf8Z(propName), value);

    protected int GetInt(string propName)
        => Ue2clrNative.ue2clr_native_get_int(NativeObject, Ue2clrNative.ToUtf8Z(propName));

    protected void SetInt(string propName, int value)
        => Ue2clrNative.ue2clr_native_set_int(NativeObject, Ue2clrNative.ToUtf8Z(propName), value);

    protected bool GetBool(string propName)
        => Ue2clrNative.ue2clr_native_get_bool(NativeObject, Ue2clrNative.ToUtf8Z(propName));

    protected void SetBool(string propName, bool value)
        => Ue2clrNative.ue2clr_native_set_bool(NativeObject, Ue2clrNative.ToUtf8Z(propName), value);

    protected float InvokeFloat(string funcName, float arg)
        => Ue2clrNative.ue2clr_native_invoke_float(NativeObject, Ue2clrNative.ToUtf8Z(funcName), arg);

    // ---- 引擎钩子（引擎 → C#）----

    /// <summary>
    /// 由 C++ 侧转发引擎钩子调用：按方法名反射分发到当前实例的方法。
    /// 支持「单 float 参数」或「无参」形式，返回值统一视为 float。
    /// 默认实现基于反射；派生类可覆写以获得更快分发。
    /// </summary>
    /// <param name="methodName">目标方法名（与引擎钩子同名）</param>
    /// <param name="arg">参数（无参方法忽略）</param>
    /// <returns>方法返回值（非 float 返回 0）</returns>
    public virtual float InvokeManaged(string methodName, float arg)
    {
        const BindingFlags Flags = BindingFlags.Public | BindingFlags.Instance;
        Type t = GetType();

        // 优先匹配单 float 参数，其次无参
        MethodInfo? m = t.GetMethod(methodName, Flags, null, new[] { typeof(float) }, null);
        if (m != null)
        {
            object? r = m.Invoke(this, new object[] { arg });
            return r is float f ? f : 0f;
        }

        m = t.GetMethod(methodName, Flags, null, Type.EmptyTypes, null);
        if (m != null)
        {
            object? r = m.Invoke(this, Array.Empty<object>());
            return r is float f ? f : 0f;
        }

        Console.WriteLine($"[ue2clr.Core] InvokeManaged: method '{methodName}' not found on {t.Name}");
        return 0f;
    }
}
