// Ue2clrClrHost.h
// 负责加载 .NET 8 CoreCLR 运行时，并调用托管侧入口方法。

#pragma once

#include "CoreMinimal.h"
#include <string>

namespace ue2clr
{
    /**
     * CoreCLR 宿主封装。
     * 单例：整个 UE 进程只加载一个运行时实例。
     */
    class FClrHost
    {
    public:
        static FClrHost& Get();

        /**
         * 初始化 CLR。
         * @param DotNetRoot   .NET 安装根目录（如 C:\Program Files\dotnet）
         * @param AssemblyPath 托管程序集绝对路径（ue2clr.Core.dll）
         * @return 是否成功
         */
        bool Initialize(const FString& DotNetRoot, const FString& AssemblyPath);

        /** 是否已初始化成功 */
        bool IsInitialized() const { return bInitialized; }

        /**
         * 调用托管静态方法：ue2clr.Core.EntryPoint::HelloFromCSharp()
         * 这是 M1 的核心验证点。
         */
        void CallHelloFromCSharp();

        /**
         * 通用：从托管程序集解析一个 [UnmanagedCallersOnly] 方法的函数指针。
         * @param TypeName   含命名空间的类名，如 "ue2clr.Core.ActorBinder"
         * @param MethodName 方法名，如 "Managed_BeginPlay"
         * @param OutFn     输出的函数指针
         * @return 是否成功
         */
        bool GetManagedFunctionPointer(const char* TypeName, const char* MethodName, void** OutFn);

        /** 关闭运行时（进程退出时调用） */
        void Shutdown();

    private:
        FClrHost() = default;
        ~FClrHost();

        bool bInitialized = false;

        /**
         * 缓存的通用委托（hostfxr 的 load_assembly_and_get_function_pointer）。
         * 以 void* 存储，避免头文件与 hostfxr.h 的同名 typedef 冲突；
         * .cpp 内转换回 load_assembly_and_get_function_pointer_fn 使用。
         */
        void* LoadAssemblyAndGetFunctionPointer = nullptr;

        /** 缓存的程序集绝对路径（宽字符串：.NET 在 Windows 上要求 char_t=wchar_t） */
        std::wstring CachedAssemblyPathW;
    };
}
