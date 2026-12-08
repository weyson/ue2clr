// HotReloadManager.h
// C++ 侧热重载协调器：监视 GameLogic.dll 变化，触发托管侧 ALC 重载。

#pragma once

#include "CoreMinimal.h"
#include "Containers/UnrealString.h"

namespace ue2clr
{
    /**
     * 热重载管理器（C++ 侧）。
     * - 监视 GameLogic.dll 文件时间戳
     * - 检测到变化时：先解除所有生命周期回调（避免卸载时悬空），
     *   再调用托管侧 Managed_ReloadGame，最后恢复回调表
     */
    class FHotReloadManager
    {
    public:
        static FHotReloadManager& Get();

        /** 启动监视（模块 Startup 时调用） */
        void Start(const FString& InGameLogicPath);

        /** 每帧 tick 检查（由模块或 Tickable 调用） */
        void Tick(float DeltaSeconds);

        /** 手动触发一次重载（调试用） */
        void TriggerReload();

    private:
        FHotReloadManager() = default;

        /** 执行一次完整的重载流程 */
        void DoReload();

        FString GameLogicPath;
        FDateTime LastWriteTime;
        double CheckInterval = 1.0;   // 每秒检查一次
        double TimeSinceLastCheck = 0.0;

        bool bWatching = false;
    };
}
