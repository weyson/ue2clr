# ue2clr

[English](README.en.md) | [简体中文](README.zh-CN.md)

> 用 **C#** 编写 Unreal Engine 5 游戏逻辑的插件。
> 在 UE 进程内托管 **.NET 8** CoreCLR，通过反射自动生成绑定，支持程序集级热重载与 VS 附加调试。

面向平台：**Windows 编辑器优先**，运行时锁定 **.NET 8 (LTS)**；目标引擎 **UE 5.4 / 5.5**。

---

## 特性

- **真 UClass**：C# 游戏类对应真正的 UClass（生成 C++ 胶水类并走 UHT），可直接拖入关卡、Details 面板编辑属性。
- **双向调用**
  - 引擎 → C#：蓝图 / C++ 调用 `*_CSharp` 的 `UFUNCTION`，转发到 C# 方法体。
  - C# → 引擎：通过反射（`ProcessEvent`）调用引擎侧 UFunction、读写 UProperty。
- **自动绑定**：`BindingGenerator` 读取反射 JSON，生成 C# Glue 与 C++ 胶水代码。
- **热重载（L1）**：修改 C# → 重新编译 → 卸载旧 `AssemblyLoadContext`、加载新程序集，无需重启编辑器。
- **VS 附加调试**：开启 CoreCLR 诊断端口，`launch.vs.json` 一键附加，可打断点。
- **打包发布**：随包分发托管程序集；支持「框架依赖」与「自带 .NET 运行时（self-contained）」两种模式。

---

## 架构

三层隔离，职责清晰：

```
┌──────────────────────────── Unreal Editor (Win) ────────────────────────────┐
│  ue2clr 插件 (C++)                                                            │
│  ┌─────────────┐   ┌──────────────────┐   ┌────────────────────────────┐    │
│  │ CLR Host    │   │ Binding Generator│   │ Hot Reload Manager         │    │
│  │ nethost /   │   │ 反射 JSON →      │   │ 监视 GameLogic.dll 时间戳   │    │
│  │ hostfxr     │   │ C# Glue + C++    │   │ ALC 卸载 / 重载            │    │
│  └──────┬──────┘   └──────────────────┘   └────────────────────────────┘    │
└─────────┼──────────────────────────────────────────────────────────────────┘
          │ in-process (函数指针直调 / P/Invoke)
┌─────────▼──────────────────────────────────────────────────────────────────┐
│  ue2clr.Core （稳定层，默认 ALC，热重载不卸载）                                │
│    Actor / ActorBinder / EngineApi / NativeBridge / HotReloadManager         │
│  GameLogic  （游戏逻辑，Collectible ALC，热重载目标）                         │
│    继承生成的 C# 基类，实现引擎钩子                                          │
└─────────────────────────────────────────────────────────────────────────────┘
```

- **ue2clr.Core** 留在默认 ALC，跨热重载保持稳定；
- **GameLogic** 加载在可卸载的 `AssemblyLoadContext` 中，是热重载的对象。

---

## 目录结构

| 路径 | 说明 |
|------|------|
| `Source/ue2clr/` | UE 插件 C++ 模块（CLR 宿主、桥接、热重载、胶水基类） |
| `Source/ue2clr/Public/NativeBridge.h` | C# → C++ 导出函数（`ue2clr_native_*`、`ue2clr_native_call_managed`） |
| `Source/ue2clr/Public/LifecycleCallbacks.h` | C++ → C# 回调函数指针表（生命周期 + 引擎钩子转发） |
| `Managed/ue2clr.Core/` | 托管稳定层（.NET 8） |
| `Managed/GameLogic/` | 游戏逻辑示例（热重载目标） |
| `Tools/BindingGenerator/` | 绑定生成器（反射 JSON → C# / C++ 代码） |
| `Tools/package-dotnet-runtime.ps1` | 把 .NET 8 运行时打进 `<Plugin>/Runtime`（self-contained） |
| `Tools/smoke-test.ps1` | 冒烟测试（不依赖 UE 工程） |
| `docs/CSharpUE_Design.md` | 需求与设计方案 |
| `ue2clr.uplugin` | 插件描述文件 |
| `launch.vs.json` | VS 附加调试配置 |

---

## 环境要求

- **Windows 10/11** — [下载](https://www.microsoft.com/software-download/windows11)
- **Unreal Engine 5.4 或 5.5**（源码版 / 安装版均可，需能编译插件）— [Epic 下载](https://www.unrealengine.com/en-US/download)；源码版见 [EpicGames/UnrealEngine](https://github.com/EpicGames/UnrealEngine)（UE 5.4 / 5.5 分支）
- **.NET 8 SDK**（构建托管）— [.NET 8.0 下载页](https://dotnet.microsoft.com/download/dotnet/8.0)；目标机若走「框架依赖」模式只需安装 [.NET 8 运行时](https://dotnet.microsoft.com/download/dotnet/8.0)（选 *Runtime*，勿选 SDK）
- **Visual Studio 2022**（C++ 工具链 + .NET 调试），用于编译插件与附加调试 — [下载](https://visualstudio.microsoft.com/downloads/)；安装时勾选 *使用 C++ 的桌面开发* 与 *.NET 桌面开发* 两个工作负载

> `global.json` 将 SDK 锁定为 `11.0.100`（`rollForward: latestMajor`）；托管项目 `TargetFramework = net8.0`。

---

## 快速开始

### 1. 构建托管侧

```powershell
# 构建 ue2clr.Core + GameLogic（Release），构建后自动把 dll/pdb 复制到 Managed/
dotnet build Managed/GameLogic/GameLogic.csproj -c Release
```

产物：`Managed/ue2clr.Core.dll`、`Managed/GameLogic.dll`（及 `.pdb`、`ue2clr.Core.runtimeconfig.json`）。

### 2. 在 UE 中启用插件

1. 将本目录放到项目的 `Plugins/ue2clr`（或引擎 `Engine/Plugins/ue2clr`）。
2. 打开 `.uproject` 启用 `ue2clr` 插件后编译（会触发模块编译）。
3. 启动编辑器，输出日志出现 `ue2clr: CoreCLR loaded ...` / `Hello from C#!` 即宿主就绪。

### 3. 热重载

修改 `Managed/GameLogic` 下的 C# 代码后重新 `dotnet build`，插件会监视 `Managed/GameLogic.dll` 时间戳并自动重载，**无需重启编辑器**。

### 4. VS 附加调试

1. 先启动 `UnrealEditor.exe`。
2. 在 VS 中用 `launch.vs.json` 的 *Attach to UnrealEditor (Managed C#)* 附加；
3. 即可在 `ue2clr.Core` / `GameLogic` 命中 C# 断点。

---

## 绑定生成器

输入为 UE 反射数据（JSON），输出 C# Glue 与 C++ 胶水类：

```powershell
dotnet run --project Tools/BindingGenerator -c Release -- `
  Tools/BindingGenerator/sample_reflection.json Tools/BindingGenerator/output
```

产物：

- `output/GeneratedCSharp/<Class>.g.cs` —— C# 绑定基类（属性读写桥接、函数映射）
- `output/GeneratedCpp/<Class>_CSharp.h/.cpp` —— 真 UClass 胶水类（继承 UE 基类并转发）

### 蓝图 ↔ C# 的双向划分（避免环路）

每个 UFunction 通过 `role` 字段分为两类：

| role | 含义 | C# 生成 | C++ 生成 |
|------|------|---------|----------|
| `hook` | 引擎钩子：C# 实现，蓝图 / C++ 可调用 | `virtual` 空实现，派生类覆写 | `UFUNCTION(BlueprintCallable)`，实现体经 `ue2clr_native_call_managed` 转发到 C# |
| `call` | 引擎调用：C# 主动调引擎 UFunction | 方法体 `InvokeFloat(...)` | 不生成（复用引擎基类 UFunction） |

调用链（hook）：

```
蓝图 TakeDamage_CSharp → ue2clr_native_call_managed → OnInvokeFunction
   → Managed_InvokeFunction → Actor.InvokeManaged("TakeDamage") → C# 覆写体
```

两条方向分离后，蓝图回调 C# 与 C# 调引擎不再相互反射，杜绝死循环。

---

## 打包发布

两种运行时部署模式：

### A. 框架依赖（默认）

目标机需预装 .NET 8 运行时。打包时以下文件以 `NonUFS` 随包分发（见 `ue2clr.Build.cs`）：

- `Binaries/Win64/nethost.dll`
- `Managed/`：`ue2clr.Core.dll`、`ue2clr.Core.pdb`、`ue2clr.Core.runtimeconfig.json`、`GameLogic.dll`、`GameLogic.pdb`

### B. 自带运行时（self-contained，目标机免装 .NET）

```powershell
pwsh -File Tools/package-dotnet-runtime.ps1
```

脚本从 `DOTNET_ROOT` 抽取 .NET 8 共享框架与 hostfxr，按便携式布局写入 `<Plugin>/Runtime/`：

```
Runtime/
  dotnet.exe
  host/fxr/<ver>/hostfxr.dll
  shared/Microsoft.NETCore.App/<ver>/...
```

CLR 宿主启动时会探测 `<Plugin>/Runtime`，命中则通过 `get_hostfxr_path(dotnet_root=Runtime)` **优先使用包内运行时**；否则回退到机器 `DOTNET_ROOT`。

---

## 冒烟测试

不依赖 UE 工程，覆盖本地可控层面（构建、程序集契约、生成器输出、随包运行时、`InvokeManaged` 动态分发）：

```powershell
pwsh -File Tools/smoke-test.ps1              # 全量
pwsh -File Tools/smoke-test.ps1 -SkipBuild   # 仅静态 / 契约检查
pwsh -File Tools/smoke-test.ps1 -SkipDynamic # 跳过临时工程动态测试
```

退出码 `0` = 通过（允许 SKIP），`1` = 存在 FAIL。

---

## 已知限制

- 仅覆盖 Windows 编辑器 / PC 打包；主机、移动平台未适配。
- 函数桥接暂为简化签名（单 `float` 参数 / 无参）；完整多参数 marshal 待扩展。
- 热重载为 L1（程序集级）——对象实例与静态状态不保留，PIE 需重启；L2（方法体替换）为后续目标。
- C++ 侧需在真实 UE 工程中编译与运行验证；本地无 UE 工程，仅托管侧与生成器可本地构建。

---

## 参考

- 设计方案：[docs/CSharpUE_Design.md](docs/CSharpUE_Design.md)
- UnrealSharp：https://unrealsharp.github.io/
- .NET Native hosting：https://learn.microsoft.com/dotnet/core/tutorials/netcore-hosting
