// LifecycleCallbacks.cpp
// 回调函数指针表的唯一定义点（初始为空，由 CLR Host 解析填充）。

#include "LifecycleCallbacks.h"

namespace ue2clr
{
    ActorCreatedFn OnActorCreated = nullptr;
    BeginPlayFn    OnBeginPlay    = nullptr;
    TickFn         OnTick         = nullptr;
    EndPlayFn      OnEndPlay      = nullptr;
    InvokeFunctionFn OnInvokeFunction = nullptr;
}
