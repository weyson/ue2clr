// Ue2clrModule.h
// UE 插件模块入口。

#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"
#include "Containers/Ticker.h"

class FUe2clrModule : public IModuleInterface
{
public:
    /** IModuleInterface */
    virtual void StartupModule() override;
    virtual void ShutdownModule() override;

private:
    /** 驱动热重载文件监视的 ticker 句柄 */
    FTSTicker::FDelegateHandle TickerHandle;
};
