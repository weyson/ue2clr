// Ue2clrExampleApi.h
// 混合开发示例：C++ 侧导出的原生 API，供 C# 调用。
// 演示「C++ 提供数据 → C# 消费」的方向。

#pragma once

#include "CoreMinimal.h"

extern "C"
{
    /**
     * 将当前引擎版本字符串以 UTF8 写入缓冲区。
     * @param buffer    输出缓冲区（由 C# 分配）
     * @param bufferLen 缓冲区长度（含结尾 0）
     */
    UE2CLR_API void ue2clr_example_get_engine_version(char* buffer, int32 bufferLen);

    /**
     * 示例计数器：每次调用自增并返回。
     * 用于验证跨语言调用能维持 C++ 侧的静态状态。
     */
    UE2CLR_API int32 ue2clr_example_next_counter();

    /**
     * 示例：由 C# 侧传入数值，C++ 侧做一次运算后返回。
     * @return value * 2 + 1
     */
    UE2CLR_API float ue2clr_example_transform(float value);
}
