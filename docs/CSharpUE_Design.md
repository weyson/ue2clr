# ue2clr：使用 C# 实现 Unreal Engine 游戏逻辑 — 需求与实现方案

> 版本：v0.2（设计稿，尚未开始编码）
> 日期：2026-12-08
> 目标引擎：Unreal Engine 5.4 / 5.5
> 优先平台：Windows 编辑器（迭代开发），后续扩展打包发布
> 已确认决策：① C# 类需"真 UClass"（编辑器可直接拖拽）；② 支持 VS 调试器附加；③ 运行时锁定 .NET 8 (LTS)

---

## 1. 背景与目标

### 1.1 项目背景

Unreal Engine 的游戏逻辑传统上由 **C++** 与 **Blueprint** 实现。本项目（代号 `ue2clr`）要实现一个 UE 插件，让开发者能够直接用 **C#** 编写游戏逻辑（Actor、Component、Subsystem、Editor 工具等），并与 UE 引擎对象系统深度集成。

### 1.2 核心目标

1. 在 UE 编辑器内用 C# 编写并运行游戏逻辑，与 C++/Blueprint 混合共存。
2. **热重载**：修改 C# 代码后无需重启编辑器（甚至无需 PIE 重启）即可生效。
3. 通过 UE 反射系统（UClass/UFunction/UProperty）自动生成 C# 绑定，开发者看到的是接近原生 C# 的 API。
4. 第一阶段聚焦 Windows 编辑器内的开发体验；打包发布（随包分发 .NET 运行时）列为二期。

### 1.3 非目标（第一阶段明确不做）

- 不做游戏内运行时的 C# 动态编译加载（脚本语言解释执行类路线）。
- 不做 PS/Xbox/移动端等主机/移动平台适配（CLR 在主机平台有授权限制，方案需另议）。
- 不要求覆盖全部引擎 API，先覆盖"游戏逻辑开发常用子集"（见 §4.4）。

---

## 2. 需求整理

### 2.1 功能需求

| 编号 | 需求 | 优先级 | 说明 |
|------|------|--------|------|
| F1 | C# 编写 Actor / ActorComponent | P0 | C# 类继承自绑定生成的 C# 基类，可拖入关卡 |
| F2 | C# 类具备"真 UClass" | P0 | C# 类对应真正的 UClass，可直接拖拽到关卡，Details 面板可编辑属性 |
| F3 | UProperty 双向绑定 | P0 | C# 字段/属性与 UE 属性同步（序列化、编辑器编辑） |
| F4 | UFunction 双向调用 | P0 | C# 可调引擎函数；引擎（蓝图/C++）可调 C# 函数 |
| F5 | 生命周期回调 | P0 | BeginPlay / Tick / EndPlay / Destroy 等 |
| F6 | 热重载 | P0 | 编辑器运行中重编译 C# 程序集并替换，不丢编辑器状态 |
| F7 | 事件/委托绑定 | P1 | C# 可绑定蓝图事件、多播委托 |
| F8 | Editor Utility | P1 | C# 编写编辑器工具（快捷按钮、窗口） |
| F9 | 打包发布 | P2 | Shipping 包内嵌 .NET 运行时随包分发 |

### 2.2 热重载的细化需求（F6 是核心诉求）

热重载按"可用性"分三级，方案按递进实现：

- **L1 程序集卸载重载**：C# 工程重新编译 → 卸载旧 AssemblyLoadContext → 加载新程序集。对象实例与静态状态不保留，PIE 需要重启。实现简单，先行落地。
- **L2 类型保留重载**：仅替换方法体（Method Body Replacement / 轻量 Hot Reload），对象实例保持有效，PIE 不重启。复杂度中等。
- **L3 全状态保留**：静态字段、订阅的委托、编辑器窗口全部保留。作为长期目标，不承诺第一阶段完成。

> 决策：第一阶段以 **L1 可用、L2 尽力** 为目标。

### 2.3 性能需求

- C# → 引擎函数调用开销 ≤ 直接 C++ 调用的 2 倍（通过函数指针直调，避免逐次 marshal）。
- Tick 等高频路径不产生额外托管堆分配（避免 GC 压力）。

### 2.4 开发者体验需求

- C# 工程直接挂载到 UE 项目（如 `Source/*.csproj`），VS / Rider 可直接 F5 调试。
- 绑定代码自动生成，不允许手工修改（标记为生成产物目录）。

---

## 3. 总体架构

```
┌────────────────────────────────────────────────────────┐
│                   Unreal Editor (Win)                  │
│                                                        │
│  ┌──────────────────────────────────────────────────┐  │
│  │              ue2clr 插件 (C++, UE Module)          │  │
│  │                                                  │  │
│  │  ┌──────────────┐  ┌──────────────┐  ┌─────────┐ │  │
│  │  │ CLR Host     │  │ Binding       │  │ Hot     │ │  │
│  │  │ (CoreCLR)    │←→│ Generator     │←→│ Reload  │ │  │
│  │  │ nethost API  │  │ (UHT 反射读   │  │ Manager │ │  │
│  │  │              │  │  取 + 代码    │  │ (ALC)   │ │  │
│  │  │              │  │  生成)        │  │         │ │  │
│  │  └──────┬───────┘  └──────┬───────┘  └────┬────┘ │  │
│  │         │                 │                │       │  │
│  └─────────┼────────────────┼────────────────┼───────┘  │
│            │                 │                │           │
└────────────┼─────────────────┼────────────────┼───────────┘
             │                 │                │
        P/Invoke /         写入磁盘         AssemblyLoadContext
        函数指针          绑定代码目录        动态加载/卸载
             │                 │                │
┌────────────▼─────────────────▼────────────────▼───────────┐
│                     托管侧 (.NET 8/9)                      │
│                                                           │
│   ┌─────────────────┐   ┌──────────────────┐              │
│   │ ue2clr.Core       │   │ <Game>.Glue       │              │
│   │ 运行时互操作层     │←→│ 自动生成绑定       │              │
│   │ (UE 类型封装)     │   │ (UClass→C# 类)    │              │
│   └─────────────────┘   └────────┬─────────┘              │
│                                  │                        │
│                        ┌─────────▼─────────┐              │
│                        │ <Game>.Logic      │              │
│                        │ 开发者写的 C# 逻辑  │              │
│                        │ (Actor/Component) │              │
│                        └───────────────────┘              │
└───────────────────────────────────────────────────────────┘
```

### 3.1 关键技术选型

| 项 | 选型 | 理由 |
|----|------|------|
| 运行时 | **.NET 8 (LTS)**，通过 `hostfxr`/`nethost` 加载 | 长期支持、CoreCLR 稳定、ALC 支持卸载，VS 调试器原生支持 |
| 宿主方式 | UE 插件内嵌 CLR（in-process hosting） | 进程内直接调用，无跨进程序列化开销 |
| 绑定数据源 | **UE 反射系统**（`UClass`、`UFunction`、`UProperty`） | 与编辑器看到的蓝图可调用 API 一致，覆盖广 |
| 代码生成 | 独立生成器（独立 exe 或编辑器内模块） | 解耦，可独立迭代 |
| C#→引擎调用 | **函数指针直调**（`delegate* unmanaged<>`） | 接近原生性能，避免逐次 marshal |
| 热重载单元 | **AssemblyLoadContext（ALC）可卸载** | .NET 官方热重载/插件模型 |

### 3.2 与同类方案的对比

| 方案 | 路线 | 状态 | 对本项目参考 |
|------|------|------|--------------|
| UnrealCLR | UE 插件内嵌 .NET 5 宿主 | 已停止维护 | 架构参考（in-process CLR） |
| UnrealSharp | 插件内嵌 .NET 8/9，自动生成 Glue，支持热重载 | 活跃（UE 5.3–5.7） | **绑定生成 + ALC 热重载的主要参考实现** |
| Epic 官方 C# Scripting | 已弃用 | 停止 | 不采用 |

> 结论：自研路线在架构上与 UnrealSharp 同代，但目标聚焦"Windows 编辑器 + 热重载"，砍掉多平台包袱，先把核心链路做扎实。

---

## 4. 详细设计

### 4.1 CLR Host（C++ 侧）

职责：
1. 插件启动时通过 `nethost` 加载 `hostfxr`，初始化 CoreCLR，进入默认应用域。
2. 暴露 C API 给托管侧：注册 C# 类型表、接收引擎函数指针表。
3. 提供 `LoadGameAssembly(path)` / `UnloadGameContext()` 两个关键入口，供热重载管理器调用。

要点：
- 使用 `AssemblyLoadContext.Collectible` 隔离游戏程序集，保证卸载时无残留托管对象被引擎侧引用。
- 引擎侧（C++）对托管对象的引用，统一通过 **弱引用句柄（GCHandle / FWeakObjectPtr 包装）** 持有，避免 CLR 卸载后悬空。

### 4.2 绑定生成器（Binding Generator）

输入：UE 反射数据（编辑器启动后遍历 `UClass` 树）。
输出：`<Game>.Glue` 项目中的 C# 文件，结构示意：

```csharp
// 自动生成 —— 请勿手改
namespace ue2clr.Glue
{
    public class AMyActor : ue2clr.Core.AActor
    {
        // UProperty -> C# 属性
        public float Health
        {
            get => _prop_Health.Get();
            set => _prop_Health.Set(value);
        }

        // UFunction -> C# 方法（函数指针直调）
        public virtual void TakeDamage(float amount)
            => _fn_TakeDamage((nint)this, amount);
    }
}
```

生成时机：
- UE 项目头文件变化（触发 UHT）后，自动重跑生成器。
- 生成结果标记为"只读/生成物"，不提交版本库（或提交但不手改）。

### 4.3 对象系统桥接（真 UClass 方案）

**目标**：每个 C# 游戏类都对应一个真正的 UClass，可直接拖拽到关卡、可在 Details 面板编辑属性。

**实现路径**：
1. **C# 侧声明**：开发者写 `[UClass] public class AMyActor : AActor`，用自定义 `[UProperty]`/`[UFunction]` 标记特性。
2. **构建期生成**：绑定生成器读取 C# 特性表，生成对应的 C++ 头文件（`.generated.h` 风格）和一个"胶水" C++ 类（如 `AMyActor_CSharp`），该类继承自真正的 UE 基类，内部持有托管实例句柄并转发所有 UFunction 调用到 C# 侧。
3. **UHT 注册**：生成的 C++ 类走标准 UHT 流程，成为引擎认可的 UClass。
4. **运行时转发**：引擎调用 `AMyActor_CSharp::BeginPlay()` → 插件通过函数指针调用对应 C# 实例的 `BeginPlay()`。

**关键机制**：
- C# 类不直接继承 C++ 类，而是通过"胶水 C++ 类"双向绑定。C# 侧看到的是生成的 Glue 基类，引擎侧看到的是标准 UClass。
- 属性同步：`[UProperty] float Health` → 生成的 C++ 类中有对应的 `float Health` UProperty，读写时通过内存偏移或 setter/getter 桥接到 C# 字段。
- 对象生命周期：引擎创建 `AMyActor_CSharp` 实例时，插件自动创建对应 C# 实例并双向绑定；引擎销毁时自动释放托管句柄。

### 4.4 第一阶段覆盖的 API 子集（P0/P1）

- `AActor` / `UActorComponent` 的生命周期与 Tick。
- 常用 `UProperty`：int / float / bool / FVector / FRotator / FString / 对象引用。
- 常用 `UFunction`：可被蓝图调用的游戏函数。
- 日志：`UE_LOG` 对应 C# `ue2clr.Log.Info(...)`。
- 时间/世界查询：`GetWorld()`、`GetGameTime()` 等。

### 4.5 VS 调试器附加

**目标**：开发者可从 Visual Studio 附加到 UE 编辑器进程，命中断点、查看 C# 变量。

**实现要点**：
1. **CLR 启动参数**：通过 `hostfxr` 初始化时传入 `DOTNET_EnableDiagnostics=1`（默认开启），确保诊断端口可用。
2. **源文件映射**：发布/调试模式下 C# PDB 与源码路径需可追溯。热重载产生的新程序集需同步更新 PDB。
3. **调试器发现**：VS 通过"托管调试"附加到进程时，能枚举到 CoreCLR 运行时。无需额外配置，但需避免把 CLR 嵌入到非默认应用域时附加失败。
4. **热重载与调试的兼容**：ALC 卸载后 VS 需重新绑定到新加载的程序集；这依赖 .NET 调试器对 ALC 的支持（.NET 8 已较完善）。

### 4.6 热重载实现（核心）

L1（先做）流程：
1. 监视 `<Game>.Logic.csproj` 输出 dll 的时间戳（或由 UBT/编译器回调触发）。
2. 触发前：通知所有 `UManagedObject` 把当前托管状态（如必要的字段值）快照到引擎侧（FStruct 暂存）。
3. 创建新的 `AssemblyLoadContext`，加载新程序集。
4. 卸载旧 ALC（`Unload()`），等待 GC 完成回收。
5. 用新程序集重建托管实例，把快照状态回填。
6. 编辑器/PIE 不重启。

风险：引擎侧若持有旧托管委托（事件订阅），需在卸载前统一解除，否则卸载失败。

---

## 5. 开发计划（里程碑）

| 里程碑 | 目标 | 交付物 | 预估 |
|--------|------|--------|------|
| M1 最小可用 | CLR 能在 UE 插件里启动，C# 打印一行日志 | 可运行插件 + 空 C# 程序集 | 1 周 |
| M2 对象桥接 | C# 派生 `UManagedObject` 并实现 BeginPlay/Tick | 一个可运行的测试 Actor | 2 周 |
| M3 绑定生成 | 反射读取 + 自动生成 Glue + 真 UClass 胶水 C++ 类 | 代码生成器 + 生成样例 | 4 周 |
| M4 热重载 L1 | 修改 C# 代码 → 不重启编辑器生效 | 热重载管理器 | 2 周 |
| M5 调试与混合开发 | VS 附加调试 + C# + C++ + 蓝图同项目协作 | 示例工程（含编辑器工具） | 2 周 |
| M6 打包发布 | Shipping 包内嵌 .NET 运行时 | 可分发 PC 包 | 2 周（二期） |

---

## 6. 风险与开放问题

| 风险 | 影响 | 对策 |
|------|------|------|
| CLR 卸载失败（残留引用） | 热重载崩溃/内存泄漏 | 严格的句柄管理；卸载前强制解除委托订阅 |
| UE 5.4/5.5 反射 API 变动 | 绑定生成器失效 | 绑定生成器做版本抽象层 |
| 热重载 L2 方法体替换复杂度超预期 | 迭代体验打折 | 先确保 L1 稳定，L2 作为优化项 |
| 主机/移动平台无法内嵌 CLR | 无法上主机 | 一期明确不做，架构预留 NativeAOT 分支 |

**已冻结的决策（v0.2）：**
1. ✅ C# 类需要"真 UClass"：每个 C# 游戏类对应真正的 UClass，可直接拖拽。
2. ✅ 支持 VS 调试器附加：CLR 启动时开启诊断，PDB 与源码可追溯。
3. ✅ 运行时锁定 .NET 8 (LTS)。

**遗留风险**：
- 真 UClass 方案要求绑定生成器同时输出 C++ 胶水代码并走 UHT，M3 复杂度上调（3 周 → 4 周）。
- 热重载与 VS 调试器的 ALC 重绑定在 .NET 8 上已较可靠，但仍需在 M4/M5 实测验证。

---

## 7. 参考资料

- UnrealSharp（活跃的 UE5 C# 插件，架构参考）：https://unrealsharp.github.io/
- UnrealCLR（已停止维护，in-process CLR 宿主参考）：https://github.com/nxrighthere/UnrealCLR
- Microsoft Native AOT interop：https://learn.microsoft.com/dotnet/core/deploying/native-aot/interop
