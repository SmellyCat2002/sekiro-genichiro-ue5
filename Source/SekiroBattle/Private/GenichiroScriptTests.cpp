#include "GenichiroScript.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBattleScriptTest, "Sekiro.Battle.GenichiroScript",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBattleScriptTest::RunTest(const FString&)
{
    FGenichiroInput In;
    In.Now = 10;
    In.Distance = 3;
    In.SelfEffects.Add(200004);
    In.SpaceDistance = [](float, float Range) { return Range; };
    FGenichiroScript Script;
    FString Error;
    TArray<FGenichiroGoal> Goals;
    auto Init = [&](int32 Id) {
        const bool Ok = Script.Initialize(Id, 17, Error);
        if (!Ok) AddError(Error);
        return Ok;
    };
    auto Run = [&](bool Interrupt) {
        const bool Ok = Script.Run(In, Interrupt, Goals, Error);
        if (!Ok) AddError(Error);
        return Ok;
    };
    auto Queued = [&](int32 Action) {
        return Goals.ContainsByPredicate([&](const FGenichiroGoal& G) {
            return G.Args.Num() >= 2 && G.Args[1] == Action;
        });
    };

    // Four independent activations avoid writes by an earlier chosen action.
    struct FCase { float Distance; int32 Slot; int64 Weight; };
    for (const FCase C : { FCase{3, 31, 30}, FCase{3.01f, 1, 5}, FCase{5, 10, 300}, FCase{7, 15, 600} })
    {
        In.Distance = C.Distance;
        if (!Init(710000) || !Run(false)) return false;
        TestEqual(TEXT("Distance band weight from the original 710000 fixture"), Script.Weights()[C.Slot], C.Weight);
        TestFalse(TEXT("Ordinary activation uses the active pool"), Script.SelectedKengeki());
        TestTrue(TEXT("Enemy 3710050 activation is observed"), Script.Observes(false, 3710050));
    }

    In.Distance = 1.8f;
    In.SelfEffects.Add(200210);
    if (!Init(710000) || !Run(false)) return false;
    TestTrue(TEXT("Strong deflection selected a clash action"), Script.SelectedKengeki());
    TestEqual(TEXT("Right deflection offers slot 17"), Script.Weights()[17], int64(100));
    TestEqual(TEXT("Right deflection omits left-side slot 10"), Script.Weights()[10], int64(0));
    In.SelfEffects.Remove(200210);
    In.SelfEffects.Add(200211);
    if (!Init(710000) || !Run(false)) return false;
    TestEqual(TEXT("Left deflection offers slot 10"), Script.Weights()[10], int64(50));
    TestEqual(TEXT("Left deflection omits right-side slot 17"), Script.Weights()[17], int64(0));
    In.SelfEffects.Remove(200211);

    In.bUseItem = true;
    if (!Run(true)) return false;
    TestTrue(TEXT("First use-item interrupt queues 3023"), Script.LastHandled() && Queued(3023));
    In.Now += 4.9;
    if (!Run(true)) return false;
    TestTrue(TEXT("Item timer suppresses a second reaction"), Goals.IsEmpty() && !Script.LastHandled());
    In.Now += .2;
    if (!Run(true)) return false;
    TestTrue(TEXT("Item timer expires"), Queued(3023));

    In.bUseItem = false;
    In.bParry = true;
    In.SelfEffects.Add(221000);
    In.EnemyEffects.Add(109970);
    if (!Run(true)) return false;
    TestTrue(TEXT("Level A responds to a front thrust with 3101"), Script.LastHandled() && Queued(3101));

    In.bParry = false;
    In.EnemyEffects.Reset();
    In.Distance = 4;
    In.EnemyEffects.Add(109031);
    if (!Init(711000) || !Run(false)) return false;
    TestEqual(TEXT("Tomoe special response retains its full weight"), Script.Weights()[18], int64(1000000000000LL));
    TestEqual(TEXT("The 64-bit draw selected slot 18 with this seed"), Script.SelectedSlot(), 18);
    return true;
}
#endif
