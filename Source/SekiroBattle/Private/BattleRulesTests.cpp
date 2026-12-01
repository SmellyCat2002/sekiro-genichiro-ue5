#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "BattleTypes.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBattleDefenseTest,"Sekiro.Battle.Defense",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBattleDefenseTest::RunTest(const FString&)
{
    FBattleDefense D; D.bGuarding=true;
    TestEqual(TEXT("Facing sword is blocked"),BattleRules::Resolve(EBattleAttack::Slash,D),EBattleResult::Block);
    TestEqual(TEXT("Held guard cannot stop the Tomoe neck grab"),BattleRules::Resolve(EBattleAttack::Grab,D),EBattleResult::Hit);
    TestEqual(TEXT("Armored neck grab permits held guard"),BattleRules::Resolve(EBattleAttack::GuardableGrab,D),EBattleResult::Block);
    TestEqual(TEXT("Thrust pierces held guard"),BattleRules::Resolve(EBattleAttack::Thrust,D),EBattleResult::Hit);
    D.bDeflecting=true;
    TestEqual(TEXT("Timed thrust deflect"),BattleRules::Resolve(EBattleAttack::Thrust,D),EBattleResult::Deflect);
    TestEqual(TEXT("Timed deflect cannot parry the Tomoe neck grab"),BattleRules::Resolve(EBattleAttack::Grab,D),EBattleResult::Hit);
    TestEqual(TEXT("Armored neck grab permits timed deflect"),BattleRules::Resolve(EBattleAttack::GuardableGrab,D),EBattleResult::Deflect);
    TestEqual(TEXT("Sweep ignores guard and deflect"),BattleRules::Resolve(EBattleAttack::Sweep,D),EBattleResult::Hit);
    D.bFacing=false;
    TestEqual(TEXT("Back attack defeats guard"),BattleRules::Resolve(EBattleAttack::Slash,D),EBattleResult::Hit);
    D.bFacing=true; D.bMikiri=true; D.bInvulnerable=true;
    TestEqual(TEXT("Invulnerable dodge evades the grab"),BattleRules::Resolve(EBattleAttack::Grab,D),EBattleResult::Miss);
    TestEqual(TEXT("Forward dodge catches thrust during invulnerability"),BattleRules::Resolve(EBattleAttack::Thrust,D),EBattleResult::Mikiri);
    D.bMikiri=false;
    TestEqual(TEXT("Ordinary dodge avoids slash"),BattleRules::Resolve(EBattleAttack::Slash,D),EBattleResult::Miss);
    D.bInvulnerable=false; D.bAirborne=true;
    TestEqual(TEXT("A grab that still makes contact can hit in air"),BattleRules::Resolve(EBattleAttack::Grab,D),EBattleResult::Hit);
    TestEqual(TEXT("Jump avoids sweep"),BattleRules::Resolve(EBattleAttack::Sweep,D),EBattleResult::JumpAvoid);
    TestEqual(TEXT("Air catches lightning"),BattleRules::Resolve(EBattleAttack::Lightning,D),EBattleResult::LightningCatch);
    D.bAirborne=false;
    TestEqual(TEXT("Ground lightning bypasses guard"),BattleRules::Resolve(EBattleAttack::Lightning,D),EBattleResult::Hit);
    D.bCanReceive=false;
    TestEqual(TEXT("Paired and dead cannot be hurt"),BattleRules::Resolve(EBattleAttack::Lightning,D),EBattleResult::Miss);
    TestTrue(TEXT("Guard spam narrows deflect window"),BattleRules::DeflectWindow(4)<BattleRules::DeflectWindow(1));
    TestTrue(TEXT("Spam has bounded minimum"),BattleRules::DeflectWindow(40)>=.065f);
    TestTrue(TEXT("Low vitality slows posture recovery"),BattleRules::RecoveryRate(.2f,13,false)<BattleRules::RecoveryRate(1,13,false));
    TestEqual(TEXT("Held guard doubles recovery"),BattleRules::RecoveryRate(.5f,13,true),2*BattleRules::RecoveryRate(.5f,13,false));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBattleWindowTest,"Sekiro.Battle.CrossFrameWindows",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBattleWindowTest::RunTest(const FString&)
{
    // A three-millisecond window is shorter than all supported frame intervals.
    // Repeat with many phase offsets, including a window wholly between frames.
    for (const int32 FPS:{30,60,120}) for (int32 Offset=0;Offset<20;++Offset)
    {
        const float Dt=1.f/FPS;
        FBattleWindow A; A.Start=.433f+Offset*.0007f; A.End=A.Start+.003f;
        FBattleWindow B; B.Start=.81f+Offset*.0007f; B.End=B.Start+.006f;
        bool SeenA=false,SeenB=false;
        for (float T=0;T<1.1f;T+=Dt)
        {
            SeenA|=BattleRules::CrossesWindow(T,T+Dt,A);
            SeenB|=BattleRules::CrossesWindow(T,T+Dt,B);
        }
        TestTrue(FString::Printf(TEXT("First short window at %d fps offset %d"),FPS,Offset),SeenA);
        TestTrue(FString::Printf(TEXT("Second short window at %d fps offset %d"),FPS,Offset),SeenB);
    }
    FBattleWindow W; W.Start=.5f; W.End=.6f;
    TestFalse(TEXT("Paused time never attacks"),BattleRules::CrossesWindow(.55f,.55f,W));
    TestFalse(TEXT("Past windows do not attack"),BattleRules::CrossesWindow(.7f,.8f,W));
    return true;
}
#endif
