// LifecycleCallbacks.h
// C++ → C# 生命周期回调函数指针表（共享声明）。
// 由 CLR Host 在模块启动时解析填充，
// 由 AManagedActor 与生成的 C++ 胶水类在生命周期中调用。

#pragma once

#include "CoreMinimal.h"

namespace ue2clr
{
    /** 第二个参数为类名（UTF8），供托管侧按类型创建实例；可为 nullptr */
    using ActorCreatedFn = void(*)(int32 ObjHandle, const char* TypeNameUtf8);
    using BeginPlayFn    = void(*)(int32 ObjHandle);
    using TickFn         = void(*)(int32 ObjHandle, float DeltaSeconds);
    using EndPlayFn      = void(*)(int32 ObjHandle);

    /**
     * 蓝图/C++ → C# 的函数转发（引擎钩子，简化：单 float 参数）。
     * @param ObjHandle   C# 实例句柄
     * @param FuncNameUtf8 目标 C# 方法名（UTF8）
     * @param FloatArg    参数（无参传 0）
     * @return 方法返回值（float；void 方法返回 0）
     */
    using InvokeFunctionFn = float(*)(int32 ObjHandle, const char* FuncNameUtf8, float FloatArg);

    /** 由 FClrHost 解析填充 */
    extern ActorCreatedFn OnActorCreated;
    extern BeginPlayFn    OnBeginPlay;
    extern TickFn         OnTick;
    extern EndPlayFn      OnEndPlay;
    extern InvokeFunctionFn OnInvokeFunction;
}
