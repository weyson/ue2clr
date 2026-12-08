using ue2clr.Core;

namespace GameLogic;

/// <summary>
/// 测试 Actor：验证热重载链路。
/// 修改此类代码 → 重新编译 dll → C++ 监视到变化 → 触发热重载，
/// 无需重启 UE 编辑器。
/// </summary>
public class TestActor : Actor
{
    private float _accumulatedTime;
    private int _tickCount;

    public override void OnCreated(int handle)
    {
        base.OnCreated(handle);
        System.Console.WriteLine($"[GameLogic.TestActor] OnCreated handle={handle} (version v2)");
    }

    public override void BeginPlay()
    {
        _accumulatedTime = 0f;
        _tickCount = 0;
        System.Console.WriteLine("[GameLogic.TestActor] BeginPlay()");
    }

    public override void Tick(float deltaSeconds)
    {
        _accumulatedTime += deltaSeconds;
        _tickCount++;

        if (_tickCount % 60 == 0)
        {
            System.Console.WriteLine(
                $"[GameLogic.TestActor] Tick #{_tickCount}, elapsed={_accumulatedTime:F2}s");
        }
    }

    public override void EndPlay()
    {
        System.Console.WriteLine(
            $"[GameLogic.TestActor] EndPlay() after {_tickCount} ticks, {_accumulatedTime:F2}s");
    }
}
