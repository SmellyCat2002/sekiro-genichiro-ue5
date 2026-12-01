#include "BattleVerifier.h"
#include "BattleGameMode.h"
#include "BattleCharacter.h"
#include "BattleCombatComponent.h"
#include "GenichiroBrainComponent.h"
#include "GenichiroMoves.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerInput.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "Engine/Engine.h"

ABattleVerifier::ABattleVerifier()
{
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.TickGroup=TG_PostUpdateWork;
    PrimaryActorTick.bTickEvenWhenPaused=true;
}
void ABattleVerifier::BeginPlay()
{
    Super::BeginPlay();
    FParse::Value(FCommandLine::Get(),TEXT("BattleVerify="),Mode);
    FParse::Value(FCommandLine::Get(),TEXT("BattleFPS="),FPS);
    FPS=FMath::Clamp(FPS,15,240);
    FApp::SetUseFixedTimeStep(true); FApp::SetFixedDeltaTime(1./FPS);
    if (FParse::Param(FCommandLine::Get(),TEXT("BattleVisual")) && GEngine) GEngine->SetMaxFPS(FPS);
    GM=GetWorld()->GetAuthGameMode<ABattleGameMode>();
    Wolf=GM?GM->Wolf.Get():nullptr; Boss=GM?GM->Boss.Get():nullptr;
    PC=Wolf?Cast<ABattlePlayerController>(Wolf->GetController()):nullptr;
    if (!Wolf || !Boss || !PC) { Check(false,TEXT("runtime actors exist")); Finish(); return; }
    Wolf->Combat->OnCombatEvent.AddDynamic(this,&ABattleVerifier::OnCombat);
    Boss->Combat->OnCombatEvent.AddDynamic(this,&ABattleVerifier::OnCombat);
    UE_LOG(LogTemp,Display,TEXT("BATTLE_VERIFY_BEGIN Mode=%s FPS=%d"),*Mode,FPS);
}
void ABattleVerifier::OnCombat(ABattleCharacter* Attacker,ABattleCharacter* Defender,EBattleResult Result,FVector Location)
{
    if (Result==EBattleResult::Hit) ++HitCount;
    if (Result==EBattleResult::Deathblow) ++Deathblows;
    if (Result==EBattleResult::Deflect && Defender==Wolf) ++Deflects;
    if (Result==EBattleResult::Mikiri) ++Mikiris;
    if (Attacker==Wolf && Defender==Boss && Result==EBattleResult::Hit && Wolf->Combat->ActiveMoveId==FName("LightningReturn")) ++LightningReturns;
    Events.Add(FString::Printf(TEXT("%.3f phase=%d %s>%s %s W=%.1f/%.1f B=%.1f/%.1f distance=%.1f move=%s t=%.3f"),
        TotalAge,GM->Phase,Attacker==Wolf?TEXT("Wolf"):TEXT("Boss"),Defender==Wolf?TEXT("Wolf"):TEXT("Boss"),
        *StaticEnum<EBattleResult>()->GetNameStringByValue(int64(Result)),Wolf->Combat->Health,Wolf->Combat->Posture,
        Boss->Combat->Health,Boss->Combat->Posture,Wolf->DistanceToOpponent(),*Boss->Combat->ActiveMoveId.ToString(),Boss->Combat->MoveTime));
}
void ABattleVerifier::Check(bool bPass,const FString& Name)
{
    Checks.Add(FString(bPass?TEXT("PASS "):TEXT("FAIL "))+Name);
    if (!bPass) ++Failures;
    UE_LOG(LogTemp,Display,TEXT("BATTLE_VERIFY %s %s"),bPass?TEXT("PASS"):TEXT("FAIL"),*Name);
}
void ABattleVerifier::NextStage() { ++Stage; Age=0.f; HitCount=0; }
void ABattleVerifier::Fixture(float Distance)
{
    GM->ClearProjectiles();
    for (ABattleCharacter* C:{Wolf.Get(),Boss.Get()})
    {
        C->Combat->Initialize(C->CharacterData);
        C->ReleaseControls(); C->HitPauseRemaining=0; C->GetMesh()->bPauseAnims=false;
        C->GetCharacterMovement()->StopMovementImmediately();
        C->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
        C->Combat->MaxHealth=C->Combat->Health=10000.f;
        C->Combat->MaxPosture=10000.f;
    }
    Boss->Brain->bEnabled=false;
    Wolf->SetActorLocation(FVector(0,0,94)); Boss->SetActorLocation(FVector(Distance,0,94));
    Wolf->SetActorRotation(FRotator::ZeroRotator); Boss->SetActorRotation(FRotator(0,180,0));
    StageOrigin=Wolf->GetActorLocation();
}
void ABattleVerifier::Contracts(float DeltaSeconds)
{
    switch (Stage)
    {
    case 0:
        if (!GM->bRoundStarted) return;
        Check(Wolf->CharacterData && Boss->CharacterData && Wolf->GetMesh()->GetAnimInstance() && Boss->GetMesh()->GetAnimInstance(),TEXT("spawned Blueprint character data and AnimInstances"));
        Check(Wolf->Combat->Gourds==5 && Wolf->Combat->Revives==1,TEXT("initial resources"));
        Fixture();
        Check(Wolf->Combat->StartMove("Slash1"),TEXT("play attack montage"));
        NextStage(); break;
    case 1:
        if (Frame%10==0) Events.Add(FString::Printf(TEXT("WOLF_SLASH t=%.3f move=%s %.3f actor=%s velocity=%s root=%s head=%s blade=%s tip=%s"),Age,*Wolf->Combat->ActiveMoveId.ToString(),Wolf->Combat->MoveTime,*Wolf->GetActorLocation().ToCompactString(),*Wolf->GetVelocity().ToCompactString(),*Wolf->GetMesh()->GetSocketLocation("Root").ToCompactString(),*Wolf->GetMesh()->GetSocketLocation("Head").ToCompactString(),*Wolf->GetMesh()->GetSocketLocation("KusabimaruBladeBase").ToCompactString(),*Wolf->GetMesh()->GetSocketLocation("KusabimaruBladeTip").ToCompactString()));
        if (Age<2.f) return;
        Check(HitCount==1,FString::Printf(TEXT("one sword window hits once (got %d)"),HitCount));
        Check(FVector::Dist2D(StageOrigin,Wolf->GetActorLocation())>5.f && FVector::Dist2D(StageOrigin,Wolf->GetActorLocation())<130.f,FString::Printf(TEXT("montage root motion moves capsule in bounded centimeters (%.2f cm)"),FVector::Dist2D(StageOrigin,Wolf->GetActorLocation())));
        Fixture(130.f); Boss->Combat->StartMove("DoubleCut"); NextStage(); break;
    case 2:
        if (Age<3.f) return;
        Check(HitCount==2,FString::Printf(TEXT("two blade windows hit independently (got %d)"),HitCount));
        Fixture(); Boss->Combat->Posture=9990.f;
        Boss->Combat->ReceiveAttack(Wolf,EBattleAttack::Slash,10,30,Boss->GetActorLocation());
        Check(Boss->Combat->State==EBattleState::DeathblowReady,TEXT("unguarded damage can break boss posture"));
        Fixture(); Wolf->Combat->MaxPosture=100; Wolf->Combat->Posture=100; Wolf->Combat->SetGuard(true);
        Check(Wolf->Combat->ReceiveAttack(Boss,EBattleAttack::Slash,30,30,Wolf->GetActorLocation())==EBattleResult::Deflect,TEXT("timed deflect result"));
        Check(Wolf->Combat->State==EBattleState::Free && Wolf->Combat->Posture==100,TEXT("successful deflect does not break full posture"));
        NextStage(); break;
    case 3:
        if (Age<.32f) return;
        Check(Wolf->Combat->ReceiveAttack(Boss,EBattleAttack::Slash,30,30,Wolf->GetActorLocation())==EBattleResult::Block,TEXT("held guard after window blocks"));
        Check(Wolf->Combat->State==EBattleState::Staggered,TEXT("ordinary block breaks full posture"));
        Fixture(); Wolf->Combat->TryDodge(FVector::ForwardVector);
        Check(Wolf->Combat->ReceiveAttack(Boss,EBattleAttack::Thrust,30,30,Wolf->GetActorLocation())==EBattleResult::Mikiri,TEXT("forward dodge triggers coordinated Mikiri"));
        NextStage(); break;
    case 4:
        if (Age<1.05f) return;
        Check(Wolf->Combat->State==EBattleState::Free && Boss->Combat->State==EBattleState::Free,TEXT("Mikiri restores controls"));
        Check(Boss->Combat->Posture>=40.f,TEXT("Mikiri awards boss posture"));
        Fixture(); Tap(EKeys::SpaceBar); NextStage(); break;
    case 5:
        if (Age<.16f) return;
        Check(Wolf->IsElevated(),TEXT("jump lifts capsule clear of floor"));
        Check(Wolf->Combat->ReceiveAttack(Boss,EBattleAttack::Sweep,30,30,Wolf->GetActorLocation())==EBattleResult::JumpAvoid,TEXT("airborne sweep avoidance"));
        Check(Wolf->Combat->ReceiveAttack(Boss,EBattleAttack::Lightning,40,30,Wolf->GetActorLocation())==EBattleResult::LightningCatch,TEXT("airborne lightning catch"));
        Check(Wolf->Combat->TryLightningReturn(),TEXT("lightning return starts while airborne"));
        NextStage(); break;
    case 6:
        if (Age<1.4f) return;
        Check(!Wolf->Combat->bHasLightning && Boss->Combat->Health<10000.f,TEXT("return projectile damages boss and clears charge"));
        Fixture(650.f); Wolf->Combat->MaxHealth=100; Wolf->Combat->Health=20;
        Check(Wolf->Combat->TryHeal(),TEXT("gourd animation starts")); NextStage(); break;
    case 7:
        if (Age<2.3f) return;
        Check(FMath::IsNearlyEqual(Wolf->Combat->Health,65.f) && Wolf->Combat->Gourds==4,TEXT("gourd commits once at consume event"));
        Wolf->Combat->ForceDeath();
        Check(Wolf->Combat->State==EBattleState::Dead,TEXT("death state and menu"));
        PC->ReviveWolf();
        Check(Wolf->Combat->Health==50 && Wolf->Combat->Revives==0,TEXT("one revival restores half vitality"));
        NextStage(); break;
    case 8:
        if (Age<2.f) return;
        Check(Wolf->Combat->State==EBattleState::Free,TEXT("revival animation restores control"));
        PC->TogglePauseMenu(); Check(UGameplayStatics::IsGamePaused(this),TEXT("pause menu pauses world"));
        PC->ResumeBattle(); Check(!UGameplayStatics::IsGamePaused(this),TEXT("resume unpauses world"));
        Fixture(125.f); Wolf->Combat->Health=42; Wolf->Combat->Gourds=3; Wolf->Combat->Revives=0;
        Boss->Combat->MaxPosture=240; Boss->Combat->AddPosture(240,true);
        Check(GM->TryDeathblow(),TEXT("first deathblow can start")); NextStage(); break;
    case 9: case 10:
        if (Age<5.f) return;
        Check(GM->Phase==Stage-8,FString::Printf(TEXT("phase advances to %d"),Stage-8));
        Check(Wolf->Combat->Health==42 && Wolf->Combat->Gourds==3 && Wolf->Combat->Revives==0,TEXT("phase preserves player resources"));
        if (Stage==10) Check(GM->TomoeData && Boss->CharacterData && Boss->CharacterData->Mesh == GM->TomoeData->Mesh &&
            Boss->CharacterData->AnimationClass == GM->TomoeData->AnimationClass, TEXT("Tomoe model and animation class switched"));
        Boss->Brain->bEnabled=false;
        Boss->Combat->AddPosture(Boss->Combat->MaxPosture,true);
        Check(GM->TryDeathblow(),TEXT("next coordinated deathblow")); NextStage(); break;
    case 11:
        if (Age<3.f) return;
        Check(GM->bWon && GM->Phase==3 && Deathblows==3,TEXT("third deathblow completes victory"));
        Check(Wolf->Combat->State==EBattleState::Victory,TEXT("victory state"));
        Check(MaxMeshOffset<220.f,TEXT("mesh/capsule attachment remains bounded"));
        Finish(); break;
    }
}
void ABattleVerifier::Key(FKey K,bool Down)
{
    if (PC) PC->InputKey(FInputKeyEventArgs(nullptr,INPUTDEVICEID_NONE,K,Down?IE_Pressed:IE_Released,Down?1.f:0.f,false,FPlatformTime::Cycles64()));
}
void ABattleVerifier::AIScenarios()
{
    auto Enable = [this]() { Boss->Brain->bEnabled = true; Boss->Brain->ResetBrain(); };
    switch (Stage)
    {
    case 0:
        if (!GM->bRoundStarted) return;
        Fixture(150); Enable(); NextStage(); break;
    case 1:
        // The castle NPC has 200050. Its opening Act15 outranks the ordinary distance bands.
        if (!Boss->Brain->LastStartedAnimation() && Age < 2.f) return;
        Check(Boss->Brain->ActivePattern == FName("Act15"), TEXT("castle opener selects source Act15"));
        Check(Boss->Brain->LastStartedAnimation() == 3014, TEXT("Act15 starts source montage 3014"));
        Check(Boss->Brain->GetEligiblePatterns().ContainsByPredicate([](const FBattlePattern& P) {
            return P.Id == FName("Act15") && P.Weight == 600.f;
        }), TEXT("runtime publishes the original opening weight"));
        Fixture(1200); Enable(); NextStage(); break;
    case 2:
        if (Age < .6f) return;
        Check(Wolf->DistanceToOpponent() < 1200.f, TEXT("scripted approach closes distance"));
        Fixture(150); Enable();
        Wolf->Combat->Health = Wolf->Combat->MaxHealth * .5f;
        Check(Wolf->Combat->TryHeal(), TEXT("player use-item event is delivered"));
        Check(Boss->Brain->LastStartedAnimation() == 3023, TEXT("armored use-item reaction starts source montage 3023"));
        NextStage(); break;
    case 3:
        Fixture(140); Enable();
        Boss->Brain->OnScriptEvent(TEXT("ParryTiming"));
        Check(Boss->Brain->LastStartedAnimation() == 3100, TEXT("front parry event starts ordinary guard"));
        Check(Boss->Combat->IsScriptGuarding(), TEXT("guard window comes from the reaction animation"));
        Fixture(160); Enable();
        Wolf->SetActorLocation(FVector(1220,1040,94));
        Boss->SetActorLocation(FVector(1220,1200,94));
        Check(!Boss->Brain->IsSpaceClear(FVector(0,1,0),300), TEXT("arena boundary blocks retreat query"));
        Fixture(800);
        Check(Boss->Combat->StartMove(GenichiroMoves::Resolve(*Boss->CharacterData, Boss->Phase, 3101), true),
            TEXT("source parry montage is playable"));
        Check(Boss->Combat->IsScriptGuarding() && Boss->Combat->IsScriptDeflecting(),
            TEXT("3101 opens shield-block and 200220 at frame zero"));
        NextStage(); break;
    case 4:
        if (Age < .8f) return;
        Check(!Boss->Combat->IsScriptGuarding() && !Boss->Combat->IsScriptDeflecting(),
            TEXT("3101 defense window has closed past source frame 20"));
        Check(Wolf->Combat->StartMove(TEXT("Thrust"), true), TEXT("start wolf thrust for effect timeline"));
        NextStage(); break;
    case 5:
    {
        if (Wolf->Combat->MoveTime < 18.f / 30.f && Age < 2.f) return;
        TSet<int32> Effects;
        Wolf->Combat->CollectScriptEffects(Effects);
        Check(Effects.Contains(109970), TEXT("wolf thrust advertises 109970 during its source window"));
        Wolf->Combat->StopMove();
        Effects.Reset();
        Wolf->Combat->CollectScriptEffects(Effects);
        Check(!Effects.Contains(109970), TEXT("interrupting the thrust retires its tag"));
        Fixture(140); Enable();
        const FName Bound = GenichiroMoves::Resolve(*Boss->CharacterData, Boss->Phase, 8600);
        Check(Boss->Combat->StartMove(Bound, true), TEXT("start native bound reaction 8600"));
        Boss->Brain->OnScriptClash();
        Check(Boss->Brain->ActivePattern == FName("Kengeki01") && Boss->Combat->ActiveMoveId == Bound,
            TEXT("native bound survives Kengeki01 ClearSubGoal at frame zero"));
        NextStage(); break;
    }
    case 6:
    {
        constexpr float ComboOpen = 18.f / 30.f; // c7100 8600 JumpTable 23.
        if (Boss->Brain->LastStartedAnimation() != 3050 && Age < ComboOpen + 3.f / FPS) return;
        Check(Boss->Brain->LastStartedAnimation() == 3050 && Age >= ComboOpen - .001f && Age <= ComboOpen + 2.1f / FPS,
            TEXT("Kengeki01 starts 3050 at the bound combo window, before the reaction montage ends"));
        Fixture(140); Enable(); NextStage(); break;
    }
    case 7:
        if (!Boss->Brain->LastStartedAnimation() && Age < 2.f) return;
        Check(Boss->Brain->LastStartedAnimation() == 3014, TEXT("castle opener ran before posture break"));
        Boss->Combat->AddPosture(Boss->Combat->MaxPosture, true);
        Check(Boss->Combat->State == EBattleState::DeathblowReady, TEXT("posture break opens a deathblow opportunity"));
        NextStage(); break;
    case 8:
    {
        if (Boss->Brain->ActivePattern.IsNone() && Age < Boss->Combat->DeathblowSeconds + 2.f) return;
        Check(!Boss->Brain->ActivePattern.IsNone() && Boss->Brain->ActivePattern != FName("Act15"),
            TEXT("after an unclaimed deathblow the close-range planner remembers the castle opener"));
        Finish(); break;
    }
    }
}
void ABattleVerifier::Tap(FKey K) { Key(K,true); Releases.Add(K,TotalAge+.045f); }
void ABattleVerifier::Duel(float DeltaSeconds)
{
    // Feed the same keyboard/mouse route as a player. No vitality, damage,
    // posture, actor transform, phase, AI eligibility or time-scale edits.
    if (GM->bWon)
    {
        Check(Deathblows==3,TEXT("normal input duel completed all three deathblows"));
        Check(MaxRootDistance<2100.f,TEXT("duel stayed inside arena"));
        Check(MaxMeshOffset<220.f,TEXT("duel mesh stayed attached to capsule"));
        Finish(); return;
    }
    if (!GM->bRoundStarted || GM->IsTransitioning()) return;
    if (Wolf->Combat->State==EBattleState::Dead)
    {
        if (Wolf->Combat->Revives>0) { PC->ReviveWolf(); return; }
        Check(false,TEXT("input duel exhausted revival")); Finish(); return;
    }
    const float Distance=Wolf->DistanceToOpponent();
    const FBattleMove* Enemy=Boss->Combat->GetActiveMove();
    float UntilHit=999.f;
    if (Enemy && Boss->Combat->State==EBattleState::Attacking)
    {
        for (const FBattleWindow& Window:Enemy->Windows)
            if (Boss->Combat->MoveTime<Window.End) UntilHit=FMath::Min(UntilHit,FMath::Max(0.f,(Window.Start-Boss->Combat->MoveTime)/Enemy->PlayRate));
        for (float T:Enemy->Projectiles)
            if (T>Boss->Combat->MoveTime-.15f) UntilHit=FMath::Min(UntilHit,FMath::Max(0.f,(T-Boss->Combat->MoveTime)/Enemy->PlayRate)+Distance/2300.f);
    }
    const bool WantMove=Distance>145.f && Wolf->Combat->CanAct();
    if (WantMove!=bMoveKey) { Key(EKeys::W,WantMove); bMoveKey=WantMove; }
    if (Wolf->Combat->bHasLightning) { Tap(EKeys::LeftMouseButton); return; }
    if (Boss->Combat->State==EBattleState::DeathblowReady)
    {
        if (Distance<180.f && Wolf->Combat->CanAct() && TotalAge>NextAttack) { Tap(EKeys::LeftMouseButton); NextAttack=TotalAge+.25f; }
        return;
    }
    if (Enemy && Enemy->Attack==EBattleAttack::Sweep && UntilHit<.32f && TotalAge>NextJump)
    { Tap(EKeys::SpaceBar); NextJump=TotalAge+.7f; return; }
    if (Enemy && Enemy->Attack==EBattleAttack::Lightning && UntilHit<.28f && TotalAge>NextJump)
    { Tap(EKeys::SpaceBar); NextJump=TotalAge+.65f; return; }
    if (Enemy && Enemy->Attack==EBattleAttack::Thrust && UntilHit<.15f && Distance<240.f && TotalAge>NextGuard)
    { Tap(EKeys::LeftShift); NextGuard=TotalAge+.48f; return; }
    if (UntilHit<.12f && Distance<400.f && TotalAge>NextGuard)
    { Tap(EKeys::RightMouseButton); NextGuard=TotalAge+.12f; return; }
    if (Wolf->Combat->Health<Wolf->Combat->MaxHealth*.4f && Wolf->Combat->Gourds>0 && UntilHit>.95f && Wolf->Combat->CanAct())
    { Tap(EKeys::R); NextAttack=TotalAge+2.1f; return; }
    const float AttackBudget=Enemy && (Enemy->Attack==EBattleAttack::Lightning || Enemy->Attack==EBattleAttack::Sweep || Enemy->Attack==EBattleAttack::Thrust)?1.f:.7f;
    if (Distance<175.f && UntilHit>AttackBudget && Wolf->Combat->CanAct() && TotalAge>NextAttack)
    { Tap(EKeys::LeftMouseButton); NextAttack=TotalAge+.12f; }
    if (Frame%FPS==0)
        Events.Add(FString::Printf(TEXT("STATUS %.2f P=%d W=%.1f/%.1f B=%.1f/%.1f distance=%.1f Wmove=%s %.2f Bmove=%s %.2f"),TotalAge,GM->Phase,Wolf->Combat->Health,Wolf->Combat->Posture,Boss->Combat->Health,Boss->Combat->Posture,Distance,*Wolf->Combat->ActiveMoveId.ToString(),Wolf->Combat->MoveTime,*Boss->Combat->ActiveMoveId.ToString(),Boss->Combat->MoveTime));
}
void ABattleVerifier::Finish()
{
    if (bDone) return; bDone=true;
    TSharedPtr<FJsonObject> Report=MakeShared<FJsonObject>();
    Report->SetStringField(TEXT("mode"),Mode); Report->SetNumberField(TEXT("fps"),FPS); Report->SetNumberField(TEXT("failures"),Failures);
    Report->SetNumberField(TEXT("seconds"),TotalAge); Report->SetNumberField(TEXT("deathblows"),Deathblows);
    Report->SetNumberField(TEXT("deflects"),Deflects); Report->SetNumberField(TEXT("mikiris"),Mikiris); Report->SetNumberField(TEXT("lightning_returns"),LightningReturns);
    Report->SetNumberField(TEXT("max_mesh_offset_cm"),MaxMeshOffset);
    TArray<TSharedPtr<FJsonValue>> Rows; for (const FString& C:Checks) Rows.Add(MakeShared<FJsonValueString>(C)); Report->SetArrayField(TEXT("checks"),Rows);
    FString Json; FJsonSerializer::Serialize(Report.ToSharedRef(),TJsonWriterFactory<>::Create(&Json));
    const FString Name=FPaths::ProjectSavedDir()/FString::Printf(TEXT("Battle/verify_%s_%d"),*Mode,FPS);
    FFileHelper::SaveStringToFile(Json,*(Name+TEXT(".json")));
    FFileHelper::SaveStringArrayToFile(Events,*(Name+TEXT(".events.txt")));
    UE_LOG(LogTemp,Display,TEXT("BATTLE_VERIFY_END Failures=%d Report=%s"),Failures,*Name);
    if (FParse::Param(FCommandLine::Get(),TEXT("BattleVisual")))
    {
        for (const auto& Pair:Releases) Key(Pair.Key,false);
        Releases.Empty(); Key(EKeys::W,false); Key(EKeys::RightMouseButton,false);
        FApp::SetUseFixedTimeStep(false);
        return; // Leave the rendered result available for victory UI and ragdoll inspection.
    }
    FGenericPlatformMisc::RequestExitWithStatus(false,Failures?1:0);
}
void ABattleVerifier::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (bDone || !Wolf || !Boss) return;
    Age+=DeltaSeconds; TotalAge+=DeltaSeconds; ++Frame;
    TArray<FKey> Released;
    for (const auto& Pair:Releases) if (TotalAge>=Pair.Value) { Key(Pair.Key,false); Released.Add(Pair.Key); }
    for (FKey K:Released) Releases.Remove(K);
    for (ABattleCharacter* C:{Wolf.Get(),Boss.Get()})
    {
        if (C->Combat->State!=EBattleState::Dead)
            MaxMeshOffset=FMath::Max(MaxMeshOffset,float(FVector::Dist(C->GetActorLocation(),C->GetMesh()->GetComponentLocation())));
        MaxRootDistance=FMath::Max(MaxRootDistance,float(C->GetActorLocation().Size2D()));
    }
    if (TotalAge>600.f) { Check(false,TEXT("ten minute verification timeout")); Finish(); return; }
    if (Mode.Equals(TEXT("duel"),ESearchCase::IgnoreCase)) Duel(DeltaSeconds);
    else if (Mode.Equals(TEXT("ai"),ESearchCase::IgnoreCase)) AIScenarios();
    else if (Mode.Equals(TEXT("restart"),ESearchCase::IgnoreCase))
    {
        static int32 TravelCount=0;
        if (!GM->bRoundStarted) return;
        if (TravelCount++==0)
        {
            Wolf->Combat->Health=7; Wolf->Combat->Gourds=0; Wolf->Combat->Revives=0;
            Wolf->Combat->ForceDeath(); PC->RestartBattle();
        }
        else
        {
            Check(GM->Phase==0 && Wolf->Combat->Health==100 && Wolf->Combat->Gourds==5 && Wolf->Combat->Revives==1,TEXT("restart reloads opening phase with fresh resources"));
            Check(Wolf->Opponent==Boss && Wolf->Combat->CanAct(),TEXT("restart restores opponent and controls")); Finish();
        }
    }
    else Contracts(DeltaSeconds);
}
