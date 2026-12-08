using ue2clr.Core;

namespace GameLogic;

/// <summary>
/// M5 混合开发示例：演示 C# 游戏逻辑 ↔ C++ 引擎代码的协作。
/// - BeginPlay/Tick 由 C++ 侧（AManagedActor / 生成的胶水类）驱动
/// - 通过 EngineApi 反向调用 C++ 导出的原生函数
/// </summary>
public class HybridActor : Actor
{
    private string _engineVersion = "unknown";
    private int _tickCount;

    public override void BeginPlay()
    {
        _tickCount = 0;

        // C# → C++：读取引擎版本
        _engineVersion = EngineApi.GetEngineVersion();
        Console.WriteLine($"[GameLogic.HybridActor] BeginPlay, engine version = {_engineVersion}");
        EngineApi.Log($"HybridActor BeginPlay on {_engineVersion}");
    }

    public override void Tick(float deltaSeconds)
    {
        _tickCount++;

        // 每 120 帧演示一次跨语言调用，避免日志过多
        if (_tickCount % 120 == 0)
        {
            int counter = EngineApi.NextCounter();
            float doubled = EngineApi.Transform(_tickCount);
            Console.WriteLine(
                $"[GameLogic.HybridActor] Tick #{_tickCount}: native counter={counter}, transform({_tickCount})={doubled}");
        }
    }

    public override void EndPlay()
    {
        Console.WriteLine($"[GameLogic.HybridActor] EndPlay after {_tickCount} ticks");
    }
}
