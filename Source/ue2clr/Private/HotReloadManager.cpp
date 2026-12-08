// HotReloadManager.cpp
// C++ 侧热重载协调器实现。

#include "HotReloadManager.h"
#include "Ue2clrLog.h"
#include "Ue2clrClrHost.h"
#include "LifecycleCallbacks.h"
#include "ManagedActorBridge.h"

namespace ue2clr
{
    // 热重载时调用的托管入口签名
    using ReloadGameFn = void(STDMETHODCALLTYPE*)(const char* pathUtf8);

    FHotReloadManager& FHotReloadManager::Get()
    {
        static FHotReloadManager Instance;
        return Instance;
    }

    void FHotReloadManager::Start(const FString& InGameLogicPath)
    {
        GameLogicPath = InGameLogicPath;

        if (FPaths::FileExists(GameLogicPath))
        {
            LastWriteTime = IFileManager::Get().GetTimeStamp(*GameLogicPath);
            bWatching = true;
            UE_LOG(LogUe2clr, Log, TEXT("ue2clr.HotReload: watching %s (last write %s)"),
                *GameLogicPath, *LastWriteTime.ToString());
        }
        else
        {
            UE_LOG(LogUe2clr, Warning, TEXT("ue2clr.HotReload: game logic dll not found: %s"), *GameLogicPath);
        }
    }

    void FHotReloadManager::Tick(float DeltaSeconds)
    {
        if (!bWatching) return;

        TimeSinceLastCheck += DeltaSeconds;
        if (TimeSinceLastCheck < CheckInterval) return;
        TimeSinceLastCheck = 0.0;

        FDateTime CurrentTime = IFileManager::Get().GetTimeStamp(*GameLogicPath);
        if (CurrentTime != LastWriteTime)
        {
            UE_LOG(LogUe2clr, Log, TEXT("ue2clr.HotReload: dll changed, reloading..."));
            LastWriteTime = CurrentTime;
            DoReload();
        }
    }

    void FHotReloadManager::TriggerReload()
    {
        UE_LOG(LogUe2clr, Log, TEXT("ue2clr.HotReload: manual reload triggered"));
        DoReload();
    }

    void FHotReloadManager::DoReload()
    {
        // ---- 第 1 步：冻结生命周期回调，防止卸载时悬空 ----
        // 保存当前回调指针，然后置空
        ActorCreatedFn SavedActorCreated = OnActorCreated;
        BeginPlayFn    SavedBeginPlay    = OnBeginPlay;
        TickFn         SavedTick         = OnTick;
        EndPlayFn      SavedEndPlay       = OnEndPlay;

        OnActorCreated = nullptr;
        OnBeginPlay    = nullptr;
        OnTick         = nullptr;
        OnEndPlay      = nullptr;

        UE_LOG(LogUe2clr, Log, TEXT("ue2clr.HotReload: callbacks frozen"));

        // ---- 第 2 步：调用托管侧重载 ----
        void* ReloadFnPtr = nullptr;
        if (FClrHost::Get().GetManagedFunctionPointer(
            "ue2clr.Core.ActorBinder", "Managed_ReloadGame", &ReloadFnPtr))
        {
            auto ReloadFn = (ReloadGameFn)ReloadFnPtr;
            std::string PathUtf8 = TCHAR_TO_UTF8(*GameLogicPath);
            ReloadFn(PathUtf8.c_str());
            UE_LOG(LogUe2clr, Log, TEXT("ue2clr.HotReload: managed reload invoked"));
        }
        else
        {
            UE_LOG(LogUe2clr, Error, TEXT("ue2clr.HotReload: failed to resolve Managed_ReloadGame"));
        }

        // ---- 第 3 步：恢复回调指针 ----
        OnActorCreated = SavedActorCreated;
        OnBeginPlay    = SavedBeginPlay;
        OnTick         = SavedTick;
        OnEndPlay      = SavedEndPlay;

        UE_LOG(LogUe2clr, Log, TEXT("ue2clr.HotReload: callbacks restored, reload complete"));
    }
}
