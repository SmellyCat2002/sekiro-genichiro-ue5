#include "GenichiroMoves.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "BattleTypes.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGenichiroClashWindowTest, "Sekiro.Battle.Genichiro.ClashWindows",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGenichiroClashWindowTest::RunTest(const FString&)
{
    struct FReaction { int32 Action, FirstFrame, EndFrame; };
    for (const FReaction Reaction : {FReaction{8400, 4, 58}, FReaction{8500, 6, 48}, FReaction{8600, 18, 51}})
    {
        for (const int32 FPS : {30, 60, 120})
        {
            const float Step = 1.f / FPS;
            const float Start = Reaction.FirstFrame / 30.f;
            const float End = Reaction.EndFrame / 30.f;
            const FString Case = FString::Printf(TEXT("Armored clash %d at %d fps"), Reaction.Action, FPS);
            TestFalse(Case + TEXT(" is locked before the first permitted frame"),
                GenichiroMoves::CanChain(0, Reaction.Action, 23, Start - Step, Start - Step * .5f));
            TestTrue(Case + TEXT(" accepts a combo when the tick crosses that frame"),
                GenichiroMoves::CanChain(0, Reaction.Action, 23, Start - Step * .5f, Start + Step * .5f));
            TestFalse(Case + TEXT(" cannot start a combo after the window"),
                GenichiroMoves::CanChain(0, Reaction.Action, 23, End + Step * .5f, End + Step));
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGenichiroMoveAssetsTest, "Sekiro.Battle.Genichiro.SourceMoves",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGenichiroMoveAssetsTest::RunTest(const FString& Parameters)
{
    for (const int32 Phase : {0, 2})
    {
        const TCHAR* Role = Phase == 2 ? TEXT("Tomoe") : TEXT("Armored");
        const FString AssetPath = FString::Printf(TEXT("/Game/Sekiro/Battle/Data/DA_%s.DA_%s"), Role, Role);
        UBattleCharacterData* Asset = LoadObject<UBattleCharacterData>(nullptr, *AssetPath);
        if (!TestNotNull(*AssetPath, Asset)) return false;
        UBattleCharacterData* Data = DuplicateObject<UBattleCharacterData>(Asset, GetTransientPackage());
        GenichiroMoves::Prepare(*Data, Phase);
        const FName Attack = GenichiroMoves::Resolve(*Data, Phase, 3000);
        const FBattleMove* Move = Data->Moves.Find(Attack);
        if (!TestNotNull(TEXT("script attack resolves on the imported skeletal mesh"), Move)) return false;
        TestTrue(TEXT("has playable montage"), Move->Montage != nullptr);
        if (!TestEqual(TEXT("first cut has one sword window"), Move->Windows.Num(), 1)) return false;
        TestEqual(TEXT("first damaging frame"), FMath::RoundToInt(Move->Windows[0].Start * 30.f), 20);
        TestEqual(TEXT("last damaging frame"), FMath::RoundToInt(Move->Windows[0].End * 30.f), 25);
        TestTrue(TEXT("blade has visible length in the sampled pose"), Move->Blade.ContainsByPredicate(
            [](const FBattleBladeSample& S) { return FVector::Dist(S.Base, S.Tip) > 10.f; }));
        TestTrue(TEXT("combo may follow on frame 27"), GenichiroMoves::CanChain(Phase, 3000, 23, .89f, .91f));
        TestFalse(TEXT("fresh attack still locked on frame 27"), GenichiroMoves::CanChain(Phase, 3000, 86, .89f, .91f));
        TestEqual(TEXT("3101 borrows motion, keeps event identity"), GenichiroMoves::EventAnimationId(Phase, 3101), 3101);
        const FName Parry = GenichiroMoves::Resolve(*Data, Phase, 3101);
        const FBattleMove* ParryMove = Data->Moves.Find(Parry);
        if (!TestNotNull(TEXT("parry motion import resolves"), ParryMove)) return false;
        TestTrue(TEXT("parry uses the documented 3100 motion"), ParryMove->Source.EndsWith(TEXT("003100")));
        TestEqual(TEXT("3092 imports the whole 8603 animation"), GenichiroMoves::EventAnimationId(Phase, 3092), 8603);
        TestTrue(TEXT("3092 can be played"), !GenichiroMoves::Resolve(*Data, Phase, 3092).IsNone());
        TestTrue(TEXT("unmapped step does not substitute another action"), GenichiroMoves::Resolve(*Data, Phase, 5211).IsNone());
        const auto Find = [&](int32 Id) { return Data->Moves.Find(GenichiroMoves::Resolve(*Data, Phase, Id)); };
        const FBattleMove* Grab = Find(3021);
        const FBattleMove* Thrust = Find(3025);
        const FBattleMove* PhaseAttack = Find(3008);
        const FBattleMove* ThunderBow = Find(3039);
        const FBattleMove* ThunderSword = Find(3042);
        const FBattleMove* ThunderSweep = Find(3043);
        if (!Grab || !Thrust || !PhaseAttack || !ThunderBow || !ThunderSword || !ThunderSweep)
        {
            AddError(TEXT("One or more source attack motions are missing"));
            return false;
        }
        if (!TestEqual(TEXT("neck grab has one contact window"), Grab->Windows.Num(), 1)) return false;
        TestTrue(TEXT("neck grab window overrides the authored sweep"), Grab->Windows[0].bOverrideAttack);
        TestEqual(TEXT("neck grab preserves variant-specific guard flags"), Grab->Windows[0].Attack,
            Phase == 2 ? EBattleAttack::Grab : EBattleAttack::GuardableGrab);
        TestEqual(TEXT("grab telegraph starts on frame 0"), Grab->PerilAt, 0.f);
        if (!TestEqual(TEXT("Mikiri sensor shares the real thrust window"), Thrust->Windows.Num(), 1)) return false;
        TestEqual(TEXT("impact type of the 3025 stab"), Thrust->Windows[0].Attack, EBattleAttack::Thrust);
        TestEqual(TEXT("3008 changes weapon between phases"), PhaseAttack->Attack, Phase == 2 ? EBattleAttack::Thrust : EBattleAttack::Arrow);
        if (!TestEqual(TEXT("3039 spawns one projectile"), ThunderBow->ProjectileTypes.Num(), 1)) return false;
        TestEqual(TEXT("3039 spawns a lightning projectile"), ThunderBow->ProjectileTypes[0], EBattleAttack::Lightning);
        TestEqual(TEXT("3042 melee lightning"), ThunderSword->Attack, EBattleAttack::Lightning);
        TestEqual(TEXT("3043 melee lightning"), ThunderSweep->Attack, EBattleAttack::Lightning);
        if (Phase == 2)
        {
            TestEqual(TEXT("3042 telegraph starts on frame 25"), FMath::RoundToInt(ThunderSword->PerilAt * 30.f), 25);
            TestEqual(TEXT("3043 telegraph starts on frame 35"), FMath::RoundToInt(ThunderSweep->PerilAt * 30.f), 35);
        }
        else
        {
            const FBattleMove* Mixed = Find(3032);
            if (!Mixed || !TestEqual(TEXT("3032 has two impacts"), Mixed->Windows.Num(), 2)) return false;
            TestEqual(TEXT("3032 opening is deflectable"), Mixed->Windows[0].Attack, EBattleAttack::Slash);
            TestEqual(TEXT("3032 ends with the low sweep"), Mixed->Windows[1].Attack, EBattleAttack::Sweep);
        }
    }
    return true;
}
#endif
