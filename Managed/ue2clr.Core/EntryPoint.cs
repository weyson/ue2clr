using System.Runtime.InteropServices;

namespace ue2clr.Core;

/// <summary>
/// 托管侧入口。
/// 由 UE 插件 C++ 侧通过 LoadAssemblyAndGetFunctionPointer 调用。
/// </summary>
public static class EntryPoint
{
    /// <summary>
    /// M1 验证方法：被 UE C++ 调用，打印一行日志并返回 0。
    /// </summary>
    [UnmanagedCallersOnly(EntryPoint = "HelloFromCSharp")]
    public static int HelloFromCSharp()
    {
        Console.WriteLine("[ue2clr.Core] Hello from C#! CoreCLR is running inside Unreal Engine.");
        System.Diagnostics.Debug.WriteLine("[ue2clr.Core] Debug output: HelloFromCSharp invoked.");
        return 0;
    }
}
