// ManagedActorBridge.h
// C++ 侧桥接层：把 UE Actor 生命周期转发到 C# 托管实例。

#pragma once

#include "CoreMinimal.h"
#include "gameframework/Actor.h"
#include "ManagedActorBridge.generated.h"

/**
 * 通用桥接 Actor。
 * 所有 C# 游戏类在 M2 阶段先映射到这个类之下（真 UClass 生成在 M3）。
 */
UCLASS()
class UE2CLR_API AManagedActor : public AActor
{
    GENERATED_BODY()

public:
    AManagedActor();

    /** 由插件在运行时设置：对应的 C# 托管对象句柄 */
    void SetManagedHandle(int32 InHandle) { ManagedHandle = InHandle; }
    int32 GetManagedHandle() const { return ManagedHandle; }

    //~ Begin AActor Interface
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    //~ End AActor Interface

protected:
    /** C# 托管实例的注册句柄（-1 表示未绑定） */
    UPROPERTY()
    int32 ManagedHandle = -1;
};
