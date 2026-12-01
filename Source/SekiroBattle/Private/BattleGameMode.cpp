#include "BattleGameMode.h"
#include "BattleCharacter.h"
#include "BattleCombatComponent.h"
#include "GenichiroBrainComponent.h"
#include "BattleProjectile.h"
#include "BattleHUDWidget.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "EnhancedInputComponent.h"
#include "InputAction.h"
#include "Kismet/GameplayStatics.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "BattleVerifier.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

ABattleGameMode::ABattleGameMode()
{
    PrimaryActorTick.bCanEverTick=true;
    DefaultPawnClass=ABattleCharacter::StaticClass();
    PlayerControllerClass=ABattlePlayerController::StaticClass();
    BossClass=ABattleCharacter::StaticClass();
}

void ABattleGameMode::BeginPlay()
{
    Super::BeginPlay();
    Wolf=Cast<ABattleCharacter>(UGameplayStatics::GetPlayerPawn(this,0));
    if (!Wolf || !BossClass) { UE_LOG(LogTemp,Error,TEXT("BATTLE: player or BossClass missing")); return; }
    FActorSpawnParameters Params; Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
    Boss=GetWorld()->SpawnActor<ABattleCharacter>(BossClass,BossSpawn,FRotator(0,180.f,0),Params);
    if (!Boss || !Boss->CharacterData || !Wolf->CharacterData)
    { UE_LOG(LogTemp,Error,TEXT("BATTLE: required character data missing")); return; }
    Boss->bBoss=true; Boss->Brain->bEnabled=true;
    Wolf->Opponent=Boss; Boss->Opponent=Wolf;
    Wolf->bLockedOn=true;
    Wolf->Combat->SetState(EBattleState::Transition);
    Boss->Combat->SetState(EBattleState::Transition);
    SetAnnouncement(FText::FromString(TEXT("苇名弦一郎")),1.5f);
    UE_LOG(LogTemp,Display,TEXT("BATTLE_READY Wolf=%s Boss=%s"),*Wolf->CharacterData->GetName(),*Boss->CharacterData->GetName());
#if !UE_BUILD_SHIPPING
    FString VerifyMode;
    if (FParse::Value(FCommandLine::Get(),TEXT("BattleVerify="),VerifyMode)) GetWorld()->SpawnActor<ABattleVerifier>();
#endif
}

bool ABattleGameMode::AlignPair(float Distance)
{
    if (!Wolf || !Boss || Wolf->DistanceToOpponent()>260.f || Wolf->GetCharacterMovement()->IsFalling()) return false;
    FVector Forward=(Boss->GetActorLocation()-Wolf->GetActorLocation()).GetSafeNormal2D();
    if (Forward.IsNearlyZero()) Forward=Wolf->GetActorForwardVector();
    FVector Desired=Boss->GetActorLocation()-Forward*Distance; Desired.Z=Wolf->GetActorLocation().Z;
    FHitResult Hit; FCollisionQueryParams Params(SCENE_QUERY_STAT(BattlePairSpace),false,Wolf); Params.AddIgnoredActor(Boss);
    if (GetWorld()->SweepSingleByChannel(Hit,Wolf->GetActorLocation(),Desired,FQuat::Identity,ECC_Visibility,FCollisionShape::MakeCapsule(31.f,85.f),Params)) return false;
    Wolf->GetCapsuleComponent()->IgnoreActorWhenMoving(Boss,true);
    Boss->GetCapsuleComponent()->IgnoreActorWhenMoving(Wolf,true);
    Wolf->SetActorLocation(Desired,false);
    Wolf->SetActorRotation(Forward.Rotation());
    Boss->SetActorRotation((-Forward).Rotation());
    Wolf->ReleaseControls();
    Wolf->GetCharacterMovement()->StopMovementImmediately();
    Boss->GetCharacterMovement()->StopMovementImmediately();
    Wolf->GetMesh()->bPauseAnims=false; Boss->GetMesh()->bPauseAnims=false;
    Wolf->HitPauseRemaining=Boss->HitPauseRemaining=0.f;
    return true;
}

bool ABattleGameMode::TryDeathblow()
{
    if (!bRoundStarted || bWon || PairRemaining>0.f || !Wolf || !Boss || !Wolf->Combat->CanAct() || Boss->Combat->State!=EBattleState::DeathblowReady || Wolf->DistanceToOpponent()>190.f) return false;
    if (!AlignPair(115.f)) return false;
    ClearProjectiles();
    bDeathblowPair=true; bMikiriPair=false; bModelSwitched=false;
    PairPhase=Phase;
    PairRemaining=2.3f;
    Boss->Brain->DiscardPlan();
    Wolf->Combat->StartMove("Execute",true);
    Boss->Combat->StartMove("ExecutionVictim",true);
    Wolf->Combat->SetState(EBattleState::Paired);
    Boss->Combat->SetState(EBattleState::Paired);
    Wolf->bLockedOn=true;
    SetAnnouncement(FText::FromString(TEXT("忍 殺")),1.2f);
    Wolf->Combat->OnCombatEvent.Broadcast(Wolf,Boss,EBattleResult::Deathblow,Boss->GetActorLocation());
    UE_LOG(LogTemp,Display,TEXT("BATTLE_DEATHBLOW Phase=%d WolfHealth=%.2f Gourds=%d"),Phase,Wolf->Combat->Health,Wolf->Combat->Gourds);
    return true;
}

bool ABattleGameMode::TryMikiri(ABattleCharacter* Attacker)
{
    if (!bRoundStarted || bWon || PairRemaining>0.f || !Wolf || !Boss || Attacker!=Boss || Wolf->Combat->State!=EBattleState::Dodging) return false;
    if (!AlignPair(125.f)) return false;
    ClearProjectiles();
    bDeathblowPair=false; bMikiriPair=true;
    PairRemaining=.85f;
    Wolf->Combat->StartMove("Mikiri",true);
    Boss->Combat->StartMove("MikiriVictim",true);
    Wolf->Combat->SetState(EBattleState::Paired);
    Boss->Combat->SetState(EBattleState::Paired);
    SetAnnouncement(FText::FromString(TEXT("看破")),.7f);
    return true;
}

void ABattleGameMode::FinishPair()
{
    PairRemaining=0.f;
    if (!Wolf || !Boss) return;
    Wolf->GetCapsuleComponent()->IgnoreActorWhenMoving(Boss,false);
    Boss->GetCapsuleComponent()->IgnoreActorWhenMoving(Wolf,false);
    Wolf->Combat->StopMove(.15f); Boss->Combat->StopMove(.15f);
    Wolf->Combat->SetState(EBattleState::Free); Boss->Combat->SetState(EBattleState::Free);
    if (bDeathblowPair) AdvancePhase();
    else if (bMikiriPair) { Boss->Combat->AddPosture(44.f,true); Boss->Brain->DiscardPlan(); }
    bDeathblowPair=bMikiriPair=false;
}

void ABattleGameMode::AdvancePhase()
{
    ++Phase;
    ClearProjectiles();
    Boss->Phase=Phase; Wolf->Phase=Phase;
    if (Phase>=3)
    {
        bWon=true; bRoundStarted=false;
        Boss->Combat->ForceDeath();
        Wolf->Combat->SetState(EBattleState::Victory);
        Wolf->bLockedOn=false;
        SetAnnouncement(FText::FromString(TEXT("忍殺成功")),4.f);
        if (ABattlePlayerController* PC=Cast<ABattlePlayerController>(Wolf->GetController())) PC->ShowVictoryMenu();
        UE_LOG(LogTemp,Display,TEXT("BATTLE_VICTORY Health=%.2f Gourds=%d Revives=%d"),Wolf->Combat->Health,Wolf->Combat->Gourds,Wolf->Combat->Revives);
        return;
    }
    if (Phase==2 && TomoeData) Boss->ApplyCharacterData(TomoeData);
    else Boss->Combat->Initialize(Boss->CharacterData);
    Boss->Brain->DiscardPlan();
    IntroRemaining=Phase==2?2.4f:1.2f;
    bRoundStarted=false;
    Wolf->Combat->SetState(EBattleState::Transition);
    Boss->Combat->StartMove(Phase==2?FName("PhaseIntro"):FName("Recover"),true);
    Boss->Combat->SetState(EBattleState::Transition);
    SetAnnouncement(FText::FromString(Phase==2?TEXT("巴之雷 · 弦一郎"):TEXT("苇名弦一郎 · 再战")),IntroRemaining);
    UE_LOG(LogTemp,Display,TEXT("BATTLE_PHASE Phase=%d BossData=%s WolfHealth=%.2f Gourds=%d"),Phase,*Boss->CharacterData->GetName(),Wolf->Combat->Health,Wolf->Combat->Gourds);
}

void ABattleGameMode::ClearProjectiles()
{
    for (TActorIterator<ABattleProjectile> It(GetWorld());It;++It) It->Destroy();
}

void ABattleGameMode::RestartBattle()
{
    UGameplayStatics::SetGamePaused(this,false);
    UGameplayStatics::OpenLevel(this,FName(*UGameplayStatics::GetCurrentLevelName(this,true)));
}

void ABattleGameMode::SetAnnouncement(const FText& Text,float Seconds)
{
    Announcement=Text; AnnouncementTime=Seconds;
}

void ABattleGameMode::EndForPlayerDeath()
{
    ClearProjectiles();
    if (Boss) { Boss->Combat->StopMove(.15f); Boss->Combat->SetState(EBattleState::Free); Boss->Brain->DiscardPlan(); }
    SetAnnouncement(FText::FromString(TEXT("死")),3.f);
    if (Wolf)
        if (ABattlePlayerController* PC=Cast<ABattlePlayerController>(Wolf->GetController())) PC->ShowDeathMenu();
    UE_LOG(LogTemp,Display,TEXT("BATTLE_PLAYER_DEATH Phase=%d Revives=%d"),Phase,Wolf?Wolf->Combat->Revives:0);
}

void ABattleGameMode::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    AnnouncementTime=FMath::Max(0.f,AnnouncementTime-DeltaSeconds);
    if (PairRemaining>0.f)
    {
        PairRemaining-=DeltaSeconds;
        if (PairRemaining<=0.f) FinishPair();
    }
    else if (IntroRemaining>0.f && Wolf && Boss && !bWon)
    {
        IntroRemaining-=DeltaSeconds;
        if (IntroRemaining<=0.f)
        {
            Wolf->Combat->StopMove(.15f); Boss->Combat->StopMove(.15f);
            Wolf->Combat->SetState(EBattleState::Free); Boss->Combat->SetState(EBattleState::Free);
            bRoundStarted=true;
            Boss->Brain->DiscardPlan();
        }
    }
}

ABattlePlayerController::ABattlePlayerController()
{
    HUDClass=UBattleHUDWidget::StaticClass();
    bShowMouseCursor=false;
}
void ABattlePlayerController::BeginPlay()
{
    Super::BeginPlay();
    if (IsLocalController() && HUDClass)
    {
        BattleHUD=CreateWidget<UBattleHUDWidget>(this,HUDClass);
        BattleHUD->AddToViewport();
        SetInputMode(FInputModeGameOnly());
    }
}
void ABattlePlayerController::SetupInputComponent()
{
    Super::SetupInputComponent();
    if (UEnhancedInputComponent* Input=Cast<UEnhancedInputComponent>(InputComponent))
        if (PauseAction) Input->BindAction(PauseAction,ETriggerEvent::Started,this,&ABattlePlayerController::TogglePauseMenu);
}
void ABattlePlayerController::TogglePauseMenu()
{
    const ABattleGameMode* GM=GetWorld()->GetAuthGameMode<ABattleGameMode>();
    if (GM && GM->bWon) { ShowVictoryMenu(); return; }
    if (const ABattleCharacter* Wolf=Cast<ABattleCharacter>(GetPawn())) if (Wolf->Combat->State==EBattleState::Dead) { ShowDeathMenu(); return; }
    if (bMenuOpen) { ResumeBattle(); return; }
    if (ABattleCharacter* Wolf=Cast<ABattleCharacter>(GetPawn())) Wolf->ReleaseControls();
    bMenuOpen=true; SetPause(true); bShowMouseCursor=true;
    FInputModeGameAndUI Mode; Mode.SetHideCursorDuringCapture(false); SetInputMode(Mode);
    if (BattleHUD) BattleHUD->ShowMenu(0);
}
void ABattlePlayerController::ResumeBattle()
{
    bMenuOpen=false; SetPause(false); bShowMouseCursor=false;
    SetInputMode(FInputModeGameOnly());
    if (BattleHUD) BattleHUD->HideMenu();
    FlushPressedKeys();
}
void ABattlePlayerController::RestartBattle()
{
    ResumeBattle();
    if (ABattleGameMode* GM=GetWorld()->GetAuthGameMode<ABattleGameMode>()) GM->RestartBattle();
}
void ABattlePlayerController::ReviveWolf()
{
    ABattleCharacter* Wolf=Cast<ABattleCharacter>(GetPawn());
    if (Wolf && Wolf->Combat->TryRevive())
    {
        ResumeBattle();
        if (Wolf->Opponent) Wolf->Opponent->Brain->DiscardPlan();
        UE_LOG(LogTemp,Display,TEXT("BATTLE_REVIVE Health=%.2f Remaining=%d"),Wolf->Combat->Health,Wolf->Combat->Revives);
    }
}
void ABattlePlayerController::ShowDeathMenu()
{
    bMenuOpen=true; bShowMouseCursor=true;
    FInputModeGameAndUI Mode; Mode.SetHideCursorDuringCapture(false); SetInputMode(Mode);
    if (BattleHUD) BattleHUD->ShowMenu(1);
}
void ABattlePlayerController::ShowVictoryMenu()
{
    bMenuOpen=true; bShowMouseCursor=true;
    FInputModeGameAndUI Mode; Mode.SetHideCursorDuringCapture(false); SetInputMode(Mode);
    if (BattleHUD) BattleHUD->ShowMenu(2);
}
