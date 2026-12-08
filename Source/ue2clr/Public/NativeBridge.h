// NativeBridge.h
// C# → C++ 方向的泛型桥接：基于 UE 反射实现属性读写与函数调用。
// 这些函数通过 UE 模块导出（extern "C"），供 C# 侧 [DllImport] 调用。

#pragma once

#include "CoreMinimal.h"

// ---- 导出 API（供 C# DllImport）----
extern "C"
{
    /**
     * 通过对象句柄查找 UObject。
     * @param objHandle 由 AManagedActor 传入的 this 指针 int 表示
     * @return 对应的 UObject 指针（作为 IntPtr 返回给 C#）
     */
    UE2CLR_API void* ue2clr_native_find_object(int32 objHandle);

    /** 由 AManagedActor 在 BeginPlay 注册、EndPlay 注销 */
    UE2CLR_API void ue2clr_native_register_object(int32 objHandle, void* obj);
    UE2CLR_API void ue2clr_native_unregister_object(int32 objHandle);

    /**
     * 读取 float 属性（通过 UProperty 反射）。
     * @param objPtr   UObject 指针（IntPtr）
     * @param propName 属性名（UTF8）
     */
    UE2CLR_API float ue2clr_native_get_float(void* objPtr, const char* propName);
    UE2CLR_API void  ue2clr_native_set_float(void* objPtr, const char* propName, float value);

    UE2CLR_API int32 ue2clr_native_get_int(void* objPtr, const char* propName);
    UE2CLR_API void  ue2clr_native_set_int(void* objPtr, const char* propName, int32 value);

    UE2CLR_API bool  ue2clr_native_get_bool(void* objPtr, const char* propName);
    UE2CLR_API void  ue2clr_native_set_bool(void* objPtr, const char* propName, bool value);

    /**
     * 调用一个 UFunction（泛型，通过反射找函数并按签名 marshal 参数）。
     * M3.2 简化：只支持无返回值 + 单个 float 参数的常用形式；
     * 完整 marshal 在 M4 扩展。
     * @param objPtr    UObject 指针
     * @param funcName  函数名（UTF8）
     * @param floatArg  参数（无参传 0）
     * @return 函数返回值（float）
     */
    UE2CLR_API float ue2clr_native_invoke_float(void* objPtr, const char* funcName, float floatArg);

    /**
     * 由生成的 C++ 胶水类调用：把蓝图/C++ 的调用转发到 C# 托管实例方法（引擎钩子）。
     * 内部经 ue2clr::OnInvokeFunction 回调进入托管侧 Managed_InvokeFunction。
     * M6 简化：单 float 参数形式；void 方法忽略返回值。
     * @param objHandle 托管实例句柄（C++ 胶水类的 ManagedHandle）
     * @param funcName  目标 C# 方法名（UTF8）
     * @param floatArg  参数（无参传 0）
     * @return 托管方法返回值（float）
     */
    UE2CLR_API float ue2clr_native_call_managed(int32 objHandle, const char* funcName, float floatArg);

    /**
     * 日志输出（桥接 UE_LOG 到 C#）。
     */
    UE2CLR_API void ue2clr_native_log(const char* message);
}
