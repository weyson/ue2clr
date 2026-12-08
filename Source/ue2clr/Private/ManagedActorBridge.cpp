// ManagedActorBridge.cpp

#include "ManagedActorBridge.h"
#include "Ue2clrClrHost.h"
#include "Ue2clrLog.h"
#include "NativeBridge.h"
#include "LifecycleCallbacks.h"

AManagedActor::AManagedActor()
{
    PrimaryActorTick.bCanEverTick = true;
}

void AManagedActor::BeginPlay()
{
    Super::BeginPlay();

    // 通知 C# 侧创建托管实例（如果尚未绑定）
    if (ManagedHandle < 0)
    {
        // M2 简化：用 Actor 指针地址作为临时句柄
        ManagedHandle = reinterpret_cast<int32>(this);

        // 注册到 NativeBridge，供 C# 侧通过句柄反查 UObject
        ue2clr_native_register_object(ManagedHandle, this);

        if (ue2clr::OnActorCreated)
        {
            // 传当前 UClass 名，供托管侧按类型创建对应 C# 实例
            const UClass* Class = GetClass();
            FTCHARToUTF8 ClassNameUtf8(Class ? *Class->GetName() : TEXT(""));
            ue2clr::OnActorCreated(ManagedHandle, ClassNameUtf8.Get());
        }
    }

    if (ue2clr::OnBeginPlay)
    {
        ue2clr::OnBeginPlay(ManagedHandle);
    }

    UE_LOG(LogUe2clr, Verbose, TEXT("AManagedActor::BeginPlay handle=%d"), ManagedHandle);
}

void AManagedActor::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    if (ue2clr::OnTick)
    {
        ue2clr::OnTick(ManagedHandle, DeltaSeconds);
    }
}

void AManagedActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (ue2clr::OnEndPlay)
    {
        ue2clr::OnEndPlay(ManagedHandle);
    }

    // 从 NativeBridge 注销
    if (ManagedHandle >= 0)
    {
        ue2clr_native_unregister_object(ManagedHandle);
    }

    Super::EndPlay(EndPlayReason);
    UE_LOG(LogUe2clr, Verbose, TEXT("AManagedActor::EndPlay handle=%d"), ManagedHandle);
}
