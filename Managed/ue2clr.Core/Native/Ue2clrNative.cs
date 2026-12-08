using System;
using System.Runtime.InteropServices;
using System.Text;

namespace ue2clr.Core.Native;

/// <summary>
/// C# → C++ 方向的原生桥接声明。
/// 对应 UE 插件模块（Windows 上为 ue2clr.dll）导出的 extern "C" 函数。
/// </summary>
internal static class Ue2clrNative
{
    /// UE 插件模块 DLL 名（UE 按模块名生成，Windows 下即 ue2clr.dll）
    private const string Dll = "ue2clr";

    // ---- 对象查找 ----
    [DllImport(Dll, CallingConvention = CallingConvention.Cdecl)]
    public static extern IntPtr ue2clr_native_find_object(int objHandle);

    // ---- float 属性 ----
    [DllImport(Dll, CallingConvention = CallingConvention.Cdecl)]
    public static extern float ue2clr_native_get_float(IntPtr obj, byte[] propName);

    [DllImport(Dll, CallingConvention = CallingConvention.Cdecl)]
    public static extern void ue2clr_native_set_float(IntPtr obj, byte[] propName, float value);

    // ---- int32 属性 ----
    [DllImport(Dll, CallingConvention = CallingConvention.Cdecl)]
    public static extern int ue2clr_native_get_int(IntPtr obj, byte[] propName);

    [DllImport(Dll, CallingConvention = CallingConvention.Cdecl)]
    public static extern void ue2clr_native_set_int(IntPtr obj, byte[] propName, int value);

    // ---- bool 属性 ----
    [DllImport(Dll, CallingConvention = CallingConvention.Cdecl)]
    [return: MarshalAs(UnmanagedType.I1)]
    public static extern bool ue2clr_native_get_bool(IntPtr obj, byte[] propName);

    [DllImport(Dll, CallingConvention = CallingConvention.Cdecl)]
    public static extern void ue2clr_native_set_bool(IntPtr obj, byte[] propName, [MarshalAs(UnmanagedType.I1)] bool value);

    // ---- 函数调用（简化签名：单 float 参数）----
    [DllImport(Dll, CallingConvention = CallingConvention.Cdecl)]
    public static extern float ue2clr_native_invoke_float(IntPtr obj, byte[] funcName, float floatArg);

    // ---- 日志 ----
    [DllImport(Dll, CallingConvention = CallingConvention.Cdecl)]
    public static extern void ue2clr_native_log(byte[] message);

    // ---- 混合开发示例 API（M5）----
    [DllImport(Dll, CallingConvention = CallingConvention.Cdecl)]
    public static extern void ue2clr_example_get_engine_version(byte[] buffer, int bufferLen);

    [DllImport(Dll, CallingConvention = CallingConvention.Cdecl)]
    public static extern int ue2clr_example_next_counter();

    [DllImport(Dll, CallingConvention = CallingConvention.Cdecl)]
    public static extern float ue2clr_example_transform(float value);

    // ---- 辅助：string → UTF8 字节（零结尾）----
    public static byte[] ToUtf8Z(string s)
    {
        if (string.IsNullOrEmpty(s)) return Array.Empty<byte>();
        var bytes = Encoding.UTF8.GetBytes(s);
        var result = new byte[bytes.Length + 1];
        Array.Copy(bytes, result, bytes.Length);
        result[bytes.Length] = 0;
        return result;
    }

    // ---- 辅助：读取以 0 结尾的 UTF8 缓冲区 ----
    public static string FromUtf8Z(byte[] buffer)
    {
        if (buffer == null || buffer.Length == 0) return string.Empty;
        int len = Array.IndexOf(buffer, (byte)0);
        if (len < 0) len = buffer.Length;
        return Encoding.UTF8.GetString(buffer, 0, len);
    }
}
