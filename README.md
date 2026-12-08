# ue2clr

[English](README.md) | [简体中文](README.zh-CN.md)

> A plugin for writing **Unreal Engine 5** game logic in **C#**.
> Hosts **.NET 8** CoreCLR in-process, auto-generates bindings via reflection, and supports assembly-level hot reload plus VS attach debugging.

Primary platform: **Windows Editor-first**, runtime pinned to **.NET 8 (LTS)**; target engines **UE 5.4 / 5.5**.

---

## Features

- **Real UClass**: C# game classes map to genuine UClasses (a C++ glue class is generated and goes through UHT) — you can drag them into levels and edit properties in the Details panel.
- **Bidirectional calls**
  - Engine → C#: Blueprint / C++ calls the `*_CSharp` `UFUNCTION`, which forwards to the C# method body.
  - C# → Engine: calls engine-side UFunctions via reflection (`ProcessEvent`) and reads/writes UProperties.
- **Automatic binding**: `BindingGenerator` reads reflection JSON and emits C# Glue plus C++ glue code.
- **Hot reload (L1)**: edit C# → rebuild → unload the old `AssemblyLoadContext`, load the new assembly — no editor restart.
- **VS attach debugging**: CoreCLR diagnostics enabled; one-click attach via `launch.vs.json`, breakpoints hit.
- **Packaging**: managed assemblies ship with the package; supports both framework-dependent and self-contained (bundled .NET runtime) modes.

---

## Architecture

Three isolation layers with clear responsibilities:

```
┌──────────────────────────── Unreal Editor (Win) ────────────────────────────┐
│  ue2clr plugin (C++)                                                          │
│  ┌─────────────┐   ┌──────────────────┐   ┌────────────────────────────┐    │
│  │ CLR Host    │   │ Binding Generator│   │ Hot Reload Manager         │    │
│  │ nethost /   │   │ reflection JSON │   │ watch GameLogic.dll mtime   │    │
│  │ hostfxr     │   │ → C# Glue + C++ │   │ ALC unload / reload        │    │
│  └──────┬──────┘   └──────────────────┘   └────────────────────────────┘    │
└─────────┼──────────────────────────────────────────────────────────────────┘
          │ in-process (function-pointer direct call / P/Invoke)
┌─────────▼──────────────────────────────────────────────────────────────────┐
│  ue2clr.Core (stable layer, default ALC, never unloaded by hot reload)         │
│    Actor / ActorBinder / EngineApi / NativeBridge / HotReloadManager         │
│  GameLogic   (game logic, Collectible ALC, hot-reload target)               │
│    inherits generated C# base class, implements engine hooks                │
└─────────────────────────────────────────────────────────────────────────────┘
```

- **ue2clr.Core** stays in the default ALC and remains stable across hot reloads.
- **GameLogic** loads in a collectible `AssemblyLoadContext` — this is what hot reload replaces.

---

## Directory Layout

| Path | Purpose |
|------|---------|
| `Source/ue2clr/` | UE plugin C++ module (CLR host, bridge, hot reload, glue base classes) |
| `Source/ue2clr/Public/NativeBridge.h` | C# → C++ exports (`ue2clr_native_*`, `ue2clr_native_call_managed`) |
| `Source/ue2clr/Public/LifecycleCallbacks.h` | C++ → C# callback function-pointer table (lifecycles + engine-hook forwarding) |
| `Managed/ue2clr.Core/` | Managed stable layer (.NET 8) |
| `Managed/GameLogic/` | Game logic sample (hot-reload target) |
| `Tools/BindingGenerator/` | Binding generator (reflection JSON → C# / C++ code) |
| `Tools/package-dotnet-runtime.ps1` | Bundle the .NET 8 runtime into `<Plugin>/Runtime` (self-contained) |
| `Tools/smoke-test.ps1` | Smoke tests (no UE project required) |
| `docs/CSharpUE_Design.md` | Requirements & design doc |
| `ue2clr.uplugin` | Plugin descriptor |
| `launch.vs.json` | VS attach-debug config |

---

## Requirements

- **Windows 10/11** — [download](https://www.microsoft.com/software-download/windows11)
- **Unreal Engine 5.4 or 5.5** (source or installed build; must be able to compile plugins) — [Epic download](https://www.unrealengine.com/en-US/download); source builds at [EpicGames/UnrealEngine](https://github.com/EpicGames/UnrealEngine) (UE 5.4 / 5.5 branches)
- **.NET 8 SDK** (to build managed side) — [.NET 8.0 download page](https://dotnet.microsoft.com/download/dotnet/8.0); target machines in framework-dependent mode only need the [.NET 8 runtime](https://dotnet.microsoft.com/download/dotnet/8.0) (pick *Runtime*, not SDK)
- **Visual Studio 2022** (C++ toolset + .NET debugging) for compiling the plugin and attaching the debugger — [download](https://visualstudio.microsoft.com/downloads/); install the *Desktop development with C++* and *.NET Desktop Development* workloads

> `global.json` pins the SDK to `11.0.100` (`rollForward: latestMajor`); managed projects target `net8.0`.

---

## Quick Start

### 1. Build the managed side

```powershell
# Build ue2clr.Core + GameLogic (Release); dll/pdb auto-copy to Managed/ after build
dotnet build Managed/GameLogic/GameLogic.csproj -c Release
```

Artifacts: `Managed/ue2clr.Core.dll`, `Managed/GameLogic.dll` (plus `.pdb` and `ue2clr.Core.runtimeconfig.json`).

### 2. Enable the plugin in UE

1. Copy this directory to your project's `Plugins/ue2clr` (or engine `Engine/Plugins/ue2clr`).
2. Enable the `ue2clr` plugin in your `.uproject` and compile (triggers module build).
3. Launch the editor; when the log shows `ue2clr: CoreCLR loaded ...` / `Hello from C#!`, the host is ready.

### 3. Hot reload

After editing C# code under `Managed/GameLogic`, just run `dotnet build` again. The plugin watches the `Managed/GameLogic.dll` timestamp and reloads automatically — **no editor restart needed**.

### 4. VS attach debugging

1. Start `UnrealEditor.exe` first.
2. In VS, attach with the *Attach to UnrealEditor (Managed C#)* config from `launch.vs.json`.
3. C# breakpoints in `ue2clr.Core` / `GameLogic` will now hit.

---

## Binding Generator

Input is UE reflection data (JSON); output is C# Glue plus C++ glue classes:

```powershell
dotnet run --project Tools/BindingGenerator -c Release -- `
  Tools/BindingGenerator/sample_reflection.json Tools/BindingGenerator/output
```

Outputs:

- `output/GeneratedCSharp/<Class>.g.cs` — C# binding base class (property access bridge, function mapping)
- `output/GeneratedCpp/<Class>_CSharp.h/.cpp` — real UClass glue class (inherits the UE base and forwards)

### Blueprint ↔ C# direction split (avoiding loops)

Each UFunction is classified via the `role` field into one of two kinds:

| role | Meaning | C# generation | C++ generation |
|------|---------|---------------|---------------|
| `hook` | Engine hook: implemented in C#, callable from Blueprint / C++ | `virtual` empty body, overridden in derived classes | `UFUNCTION(BlueprintCallable)`, body forwards to C# via `ue2clr_native_call_managed` |
| `call` | Engine call: C# actively calls an engine UFunction | body `InvokeFloat(...)` | not generated (reuses the engine base UFunction) |

Call chain (hook):

```
Blueprint TakeDamage_CSharp → ue2clr_native_call_managed → OnInvokeFunction
   → Managed_InvokeFunction → Actor.InvokeManaged("TakeDamage") → C# override
```

With the two directions separated, Blueprint→C# callbacks and C#→engine calls no longer reflect into each other — dead loops are eliminated.

---

## Packaging

Two runtime deployment modes:

### A. Framework-dependent (default)

The target machine needs the .NET 8 runtime preinstalled. The following files ship with the package as `NonUFS` (see `ue2clr.Build.cs`):

- `Binaries/Win64/nethost.dll`
- `Managed/`: `ue2clr.Core.dll`, `ue2clr.Core.pdb`, `ue2clr.Core.runtimeconfig.json`, `GameLogic.dll`, `GameLogic.pdb`

### B. Bundled runtime (self-contained; target machine needs no .NET)

```powershell
pwsh -File Tools/package-dotnet-runtime.ps1
```

The script extracts the .NET 8 shared framework and hostfxr from `DOTNET_ROOT` and writes them into `<Plugin>/Runtime/` in portable layout:

```
Runtime/
  dotnet.exe
  host/fxr/<ver>/hostfxr.dll
  shared/Microsoft.NETCore.App/<ver>/...
```

On startup the CLR host probes `<Plugin>/Runtime`; if found, it **prefers the bundled runtime** via `get_hostfxr_path(dotnet_root=Runtime)`. Otherwise it falls back to the machine `DOTNET_ROOT`.

---

## Smoke Tests

No UE project required; covers everything verifiable locally (build, assembly contracts, generator output, bundled runtime, `InvokeManaged` dynamic dispatch):

```powershell
pwsh -File Tools/smoke-test.ps1              # full
pwsh -File Tools/smoke-test.ps1 -SkipBuild   # static / contract checks only
pwsh -File Tools/smoke-test.ps1 -SkipDynamic # skip the temp-project dynamic test
```

Exit code `0` = pass (SKIP allowed), `1` = at least one FAIL.

---

## Known Limitations

- Windows editor / PC packaging only; console and mobile platforms are not supported.
- Function bridge currently uses simplified signatures (single `float` parameter / no parameters); full multi-parameter marshal is pending.
- Hot reload is L1 (assembly-level) — object instances and static state are not preserved, so PIE must restart; L2 (method-body replacement) is a future goal.
- The C++ side must be compiled and validated in a real UE project; there is no UE project locally, so only the managed side and generator can be built locally.

---

## References

- Design doc: [docs/CSharpUE_Design.md](docs/CSharpUE_Design.md)
- UnrealSharp: https://unrealsharp.github.io/
- .NET Native hosting: https://learn.microsoft.com/dotnet/core/tutorials/netcore-hosting
