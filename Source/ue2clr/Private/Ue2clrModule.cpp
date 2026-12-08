// Ue2clrModule.cpp

#include "Ue2clrModule.h"
#include "Ue2clrLog.h"
#include "Ue2clrClrHost.h"
#include "ManagedActorBridge.h"
#include "LifecycleCallbacks.h"
#include "HotReloadManager.h"
#include "Interfaces/IPluginManager.h"

void FUe2clrModule::StartupModule()
{
    UE_LOG(LogUe2clr, Log, TEXT("ue2clr module starting up..."));

    // 定位 .NET 根目录
    FString DotNetRoot = FPlatformMisc::GetEnvironmentVariable(TEXT("DOTNET_ROOT"));
    if (DotNetRoot.IsEmpty())
    {
        DotNetRoot = TEXT("C:\\Program Files\\dotnet");
    }

    // 通过插件管理器定位插件基目录（兼容项目插件 / 引擎插件等不同安装位置）
    FString PluginDir;
    if (TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("ue2clr")))
    {
        PluginDir = Plugin->GetBaseDir();
    }
    else
    {
        PluginDir = FPaths::ProjectPluginsDir() / TEXT("ue2clr");
        UE_LOG(LogUe2clr, Warning, TEXT("ue2clr: plugin not registered, falling back to %s"), *PluginDir);
    }

    FString AssemblyPath = FPaths::Combine(PluginDir, TEXT("Managed"), TEXT("ue2clr.Core.dll"));

    UE_LOG(LogUe2clr, Log, TEXT("ue2clr: DOTNET_ROOT = %s"), *DotNetRoot);
    UE_LOG(LogUe2clr, Log, TEXT("ue2clr: assembly path = %s"), *AssemblyPath);

    // 初始化 CLR
    if (!ue2clr::FClrHost::Get().Initialize(DotNetRoot, AssemblyPath))
    {
        UE_LOG(LogUe2clr, Error, TEXT("ue2clr: failed to initialize CLR"));
        return;
    }

    // M2/M3：解析 C# 生命周期回调函数指针，填充全局回调表
    ue2clr::FClrHost::Get().GetManagedFunctionPointer(
        "ue2clr.Core.ActorBinder", "Managed_ActorCreated",
        reinterpret_cast<void**>(&ue2clr::OnActorCreated));
    ue2clr::FClrHost::Get().GetManagedFunctionPointer(
        "ue2clr.Core.ActorBinder", "Managed_BeginPlay",
        reinterpret_cast<void**>(&ue2clr::OnBeginPlay));
    ue2clr::FClrHost::Get().GetManagedFunctionPointer(
        "ue2clr.Core.ActorBinder", "Managed_Tick",
        reinterpret_cast<void**>(&ue2clr::OnTick));
    ue2clr::FClrHost::Get().GetManagedFunctionPointer(
        "ue2clr.Core.ActorBinder", "Managed_EndPlay",
        reinterpret_cast<void**>(&ue2clr::OnEndPlay));

    // M6：蓝图/C++ → C# 引擎钩子转发入口
    ue2clr::FClrHost::Get().GetManagedFunctionPointer(
        "ue2clr.Core.ActorBinder", "Managed_InvokeFunction",
        reinterpret_cast<void**>(&ue2clr::OnInvokeFunction));

    // M4：启动热重载监视（GameLogic.dll）
    FString GameLogicPath = FPaths::Combine(PluginDir, TEXT("Managed"), TEXT("GameLogic.dll"));
    ue2clr::FHotReloadManager::Get().Start(GameLogicPath);

    // M5：挂接 CoreTicker，驱动热重载的文件时间戳轮询
    // （此前 FHotReloadManager::Tick 无调用点，监视逻辑不会执行）
    TickerHandle = FTSTicker::GetCoreTicker().AddTicker(
        FTickerDelegate::CreateLambda([](float DeltaSeconds)
        {
            ue2clr::FHotReloadManager::Get().Tick(DeltaSeconds);
            return true; // 持续 tick
        }));

    UE_LOG(LogUe2clr, Log, TEXT("ue2clr: module startup complete"));
}

void FUe2clrModule::ShutdownModule()
{
    // 先移除 ticker，避免卸载后回调仍被触发
    if (TickerHandle.IsValid())
    {
        FTSTicker::GetCoreTicker().RemoveTicker(TickerHandle);
        TickerHandle.Reset();
    }

    ue2clr::FClrHost::Get().Shutdown();
    UE_LOG(LogUe2clr, Log, TEXT("ue2clr module shut down."));
}

IMPLEMENT_MODULE(FUe2clrModule, ue2clr);
