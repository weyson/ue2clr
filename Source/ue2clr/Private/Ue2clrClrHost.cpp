// Ue2clrClrHost.cpp
// 通过 nethost / hostfxr 加载 .NET 8 CoreCLR，并调用托管入口。
//
// 注意：.NET hosting 头文件在 Windows 上把 char_t 定义为 wchar_t，
// 因此调用 get_hostfxr_path / hostfxr_* / load_assembly_and_get_function_pointer
// 时所有字符串必须使用宽字符（宽字符串），否则无法通过编译。

#include "Ue2clrClrHost.h"
#include "Ue2clrLog.h"
#include "Misc/Paths.h"

// .NET hosting 原生头文件（来自 DOTNET_ROOT\packs\...\native）
#include "nethost.h"
#include "coreclr_delegates.h"
#include "hostfxr.h"

#include "Windows/AllowWindowsPlatformTypes.h"
#include <Windows.h>
#include "Windows/HideWindowsPlatformTypes.h"

#include <string>

namespace ue2clr
{
    namespace
    {
        // 委托签名：用于调用托管静态方法（无参，返回 int）
        using ComponentEntryPointFn = int (STDMETHODCALLTYPE*)(void);

        /** ASCII 类型名/方法名 → 宽字符串（.NET 在 Windows 上要求 char_t=wchar_t） */
        std::wstring WidenAscii(const char* In)
        {
            std::wstring Out;
            if (!In)
            {
                return Out;
            }
            for (; *In; ++In)
            {
                Out.push_back(static_cast<wchar_t>(static_cast<unsigned char>(*In)));
            }
            return Out;
        }
    }

    FClrHost& FClrHost::Get()
    {
        static FClrHost Instance;
        return Instance;
    }

    FClrHost::~FClrHost()
    {
        Shutdown();
    }

    bool FClrHost::Initialize(const FString& DotNetRoot, const FString& AssemblyPath)
    {
        if (bInitialized)
        {
            return true;
        }

        // ---- 0. 调试支持（M5）----
        // 开启 CoreCLR 诊断端口，供 Visual Studio / Rider 等托管调试器附加。
        // 默认即为 1；此处显式设置，避免被外部环境变量覆盖为 0 导致无法附加。
        FPlatformMisc::SetEnvironmentVar(TEXT("DOTNET_EnableDiagnostics"), TEXT("1"));

        // ---- 0.1 定位可选的随包 .NET 运行时（self-contained 模式，M6）----
        // 约定：<Plugin>/Runtime 内含 .NET 运行时即可视为自带运行时，
        // 打包环境下优先使用它，目标机器无需预装 .NET。支持两种布局：
        //   a) 便携式运行时（推荐）：<Runtime>/host/fxr/...、<Runtime>/shared/...
        //   b) 扁平自包含发布：<Runtime>/hostfxr.dll 直接位于根目录
        const FString ManagedDir = FPaths::GetPath(AssemblyPath);          // <Plugin>/Managed
        const FString PluginRoot = FPaths::GetPath(ManagedDir);            // <Plugin>
        const FString BundledRuntimeDir = FPaths::Combine(PluginRoot, TEXT("Runtime"));
        const bool bHasPortableRuntime =
            FPaths::DirectoryExists(FPaths::Combine(BundledRuntimeDir, TEXT("host")));
        const bool bHasFlatRuntime =
            FPaths::FileExists(FPaths::Combine(BundledRuntimeDir, TEXT("hostfxr.dll")));
        const bool bUseBundledRuntime = bHasPortableRuntime || bHasFlatRuntime;

        // ---- 1. 通过 nethost 加载 hostfxr ----
        hostfxr_initialize_for_runtime_config_fn init_fptr = nullptr;
        hostfxr_get_runtime_delegate_fn get_delegate_fptr = nullptr;

        char_t HostFxrPath[MAX_PATH] = { 0 };
        size_t HostFxrPathLen = MAX_PATH;

        std::wstring BundledRuntimeDirW;
        std::wstring DotNetRootW;
        get_hostfxr_parameters HostFxrParams;
        HostFxrParams.size = sizeof(get_hostfxr_parameters);
        HostFxrParams.assembly_path = nullptr;
        HostFxrParams.dotnet_root = nullptr;
        if (bUseBundledRuntime)
        {
            // 打包模式：优先使用随包运行时（目标机免装 .NET）
            BundledRuntimeDirW = *BundledRuntimeDir;
            HostFxrParams.dotnet_root = BundledRuntimeDirW.c_str();
        }
        else if (!DotNetRoot.IsEmpty())
        {
            // 框架依赖模式：显式使用模块解析出的 DOTNET_ROOT（含默认安装目录回退）
            DotNetRootW = *DotNetRoot;
            HostFxrParams.dotnet_root = DotNetRootW.c_str();
        }

        int GetHostFxrRC = get_hostfxr_path(HostFxrPath, &HostFxrPathLen, &HostFxrParams);
        if (GetHostFxrRC != 0)
        {
            UE_LOG(LogUe2clr, Error,
                TEXT("ue2clr: get_hostfxr_path failed (rc=%d, bundled=%d, bundled_dir=%s, DOTNET_ROOT=%s)"),
                GetHostFxrRC, bUseBundledRuntime ? 1 : 0, *BundledRuntimeDir, *DotNetRoot);
            return false;
        }

        const FString HostFxrPathStr(HostFxrPath);
        UE_LOG(LogUe2clr, Log, TEXT("ue2clr: hostfxr path = %s (bundled runtime: %s)"),
            *HostFxrPathStr, bUseBundledRuntime ? TEXT("yes") : TEXT("no"));

        HMODULE HostFxrModule = LoadLibraryW(HostFxrPath);
        if (!HostFxrModule)
        {
            UE_LOG(LogUe2clr, Error, TEXT("ue2clr: LoadLibrary hostfxr failed"));
            return false;
        }

        init_fptr = (hostfxr_initialize_for_runtime_config_fn)GetProcAddress(HostFxrModule, "hostfxr_initialize_for_runtime_config");
        get_delegate_fptr = (hostfxr_get_runtime_delegate_fn)GetProcAddress(HostFxrModule, "hostfxr_get_runtime_delegate");

        if (!init_fptr || !get_delegate_fptr)
        {
            UE_LOG(LogUe2clr, Error, TEXT("ue2clr: failed to get hostfxr exports"));
            return false;
        }

        // ---- 2. 初始化运行时 ----
        // runtimeconfig.json 命名规则：<程序集名>.runtimeconfig.json（去掉 .dll 后缀），
        // 即 <Plugin>/Managed/ue2clr.Core.runtimeconfig.json，而非 ue2clr.Core.dll.runtimeconfig.json。
        const FString RuntimeConfigPath = FPaths::ChangeExtension(AssemblyPath, TEXT("runtimeconfig.json"));
        std::wstring RuntimeConfigPathW = *RuntimeConfigPath;

        hostfxr_handle Context = nullptr;
        int InitRC = init_fptr(RuntimeConfigPathW.c_str(), nullptr, &Context);
        if (InitRC != 0 || Context == nullptr)
        {
            UE_LOG(LogUe2clr, Error, TEXT("ue2clr: hostfxr_initialize_for_runtime_config failed: %d"), InitRC);
            return false;
        }

        // ---- 3. 获取 load_assembly_and_get_function_pointer 委托并缓存 ----
        int GetDelRC = get_delegate_fptr(
            Context,
            hdt_load_assembly_and_get_function_pointer,
            (void**)&LoadAssemblyAndGetFunctionPointer);

        if (GetDelRC != 0 || !LoadAssemblyAndGetFunctionPointer)
        {
            UE_LOG(LogUe2clr, Error, TEXT("ue2clr: hostfxr_get_runtime_delegate failed: %d"), GetDelRC);
            hostfxr_close(Context);
            return false;
        }

        hostfxr_close(Context);

        // 缓存程序集路径（宽字符串，供后续解析函数指针使用）
        CachedAssemblyPathW = *AssemblyPath;

        UE_LOG(LogUe2clr, Log, TEXT("ue2clr: CoreCLR loaded, assembly = %s"), *AssemblyPath);
        bInitialized = true;

        // 解析 M1 入口
        CallHelloFromCSharp();
        return true;
    }

    bool FClrHost::GetManagedFunctionPointer(const char* TypeName, const char* MethodName, void** OutFn)
    {
        if (!bInitialized || !LoadAssemblyAndGetFunctionPointer || !OutFn)
        {
            return false;
        }

        *OutFn = nullptr;
        auto LoadFn = reinterpret_cast<load_assembly_and_get_function_pointer_fn>(LoadAssemblyAndGetFunctionPointer);
        if (!LoadFn)
        {
            return false;
        }

        const std::wstring TypeW = WidenAscii(TypeName);
        const std::wstring MethodW = WidenAscii(MethodName);

        int RC = LoadFn(
            CachedAssemblyPathW.c_str(),
            TypeW.c_str(),
            MethodW.c_str(),
            nullptr,   // delegate_type_name: nullptr 表示用 UnmanagedCallersOnly 默认签名
            nullptr,   // reserved
            OutFn
        );

        if (RC != 0 || *OutFn == nullptr)
        {
            UE_LOG(LogUe2clr, Warning, TEXT("ue2clr: failed to resolve %s::%s (rc=%d)"),
                UTF8_TO_TCHAR(TypeName), UTF8_TO_TCHAR(MethodName), RC);
            return false;
        }

        UE_LOG(LogUe2clr, Log, TEXT("ue2clr: resolved %s::%s -> %p"),
            UTF8_TO_TCHAR(TypeName), UTF8_TO_TCHAR(MethodName), *OutFn);
        return true;
    }

    void FClrHost::CallHelloFromCSharp()
    {
        void* Fn = nullptr;
        if (!GetManagedFunctionPointer("ue2clr.Core.EntryPoint", "HelloFromCSharp", &Fn))
        {
            UE_LOG(LogUe2clr, Error, TEXT("ue2clr: cannot resolve HelloFromCSharp"));
            return;
        }

        auto HelloFn = (ComponentEntryPointFn)Fn;
        int Result = HelloFn();
        UE_LOG(LogUe2clr, Log, TEXT("ue2clr: C# HelloFromCSharp returned %d"), Result);
    }

    void FClrHost::Shutdown()
    {
        if (!bInitialized)
        {
            return;
        }

        // .NET 8 没有显式 unload 运行时的 API，进程退出时由 OS 回收
        bInitialized = false;
        LoadAssemblyAndGetFunctionPointer = nullptr;
        UE_LOG(LogUe2clr, Log, TEXT("ue2clr: CLR host shutdown"));
    }
}
