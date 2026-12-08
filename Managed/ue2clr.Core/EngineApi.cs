using ue2clr.Core.Native;

namespace ue2clr.Core;

/// <summary>
/// 面向游戏逻辑的公开引擎 API 外观。
/// 屏蔽底层 P/Invoke 细节，供 GameLogic 等上层程序集调用。
/// </summary>
public static class EngineApi
{
    /// <summary>获取引擎版本字符串（由 C++ 侧读取后回传）。</summary>
    public static string GetEngineVersion()
    {
        var buffer = new byte[256];
        Ue2clrNative.ue2clr_example_get_engine_version(buffer, buffer.Length);
        return Ue2clrNative.FromUtf8Z(buffer);
    }

    /// <summary>示例：C++ 侧持有的自增计数器。</summary>
    public static int NextCounter() => Ue2clrNative.ue2clr_example_next_counter();

    /// <summary>示例：把数值交给 C++ 侧做一次运算后取回。</summary>
    public static float Transform(float value) => Ue2clrNative.ue2clr_example_transform(value);

    /// <summary>输出日志到 UE 的输出日志。</summary>
    public static void Log(string message) => Ue2clrNative.ue2clr_native_log(Ue2clrNative.ToUtf8Z(message));
}
