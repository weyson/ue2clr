// Ue2clrExampleApi.cpp
// 混合开发示例的原生实现。

#include "Ue2clrExampleApi.h"
#include "Ue2clrLog.h"
#include "Misc/EngineVersion.h"

namespace
{
    // C++ 侧持有的状态，验证 C# 多次调用可延续
    static int32 GExampleCounter = 0;
}

extern "C"
{
    void ue2clr_example_get_engine_version(char* buffer, int32 bufferLen)
    {
        if (!buffer || bufferLen <= 0)
        {
            return;
        }

        const FString Version = FEngineVersion::Current().ToString();
        FTCHARToUTF8 Utf8(*Version);

        const int32 CopyLen = FMath::Min(Utf8.Length(), bufferLen - 1);
        FMemory::Memcpy(buffer, Utf8.Get(), static_cast<SIZE_T>(CopyLen));
        buffer[CopyLen] = '\0';

        UE_LOG(LogUe2clr, Verbose, TEXT("ue2clr.Example: engine version -> %s"), *Version);
    }

    int32 ue2clr_example_next_counter()
    {
        return ++GExampleCounter;
    }

    float ue2clr_example_transform(float value)
    {
        return value * 2.0f + 1.0f;
    }
}
