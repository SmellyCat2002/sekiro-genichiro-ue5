#include "GenichiroBrainComponent.h"
#include "BattleCharacter.h"
#include "BattleCombatComponent.h"
#include "BattleGameMode.h"
#include "GenichiroMoves.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"

namespace
{
float RelativeYaw(const ABattleCharacter& From, const ABattleCharacter& To)
{
    const FVector Delta = To.GetActorLocation() - From.GetActorLocation();
    return FMath::FindDeltaAngleDegrees(From.GetActorRotation().Yaw, Delta.Rotation().Yaw);
}

double Argument(const FGenichiroGoal& Goal, int32 Index, double Default = 0.)
{
    return Goal.Args.IsValidIndex(Index) ? Goal.Args[Index] : Default;
}

bool IsLocomotion(const FString& Type)
{
    return Type == TEXT("ApproachTarget") || Type == TEXT("LeaveTarget") ||
        Type == TEXT("SidewayMove") || Type == TEXT("Turn") || Type == TEXT("Wait");
}

FName SlotName(bool bKengeki, int32 Slot)
{
    return FName(*FString::Printf(TEXT("%s%02d"), bKengeki ? TEXT("Kengeki") : TEXT("Act"), Slot));
}

int32 QueuedActionGate(const FString& Type)
{
    if (Type.StartsWith(TEXT("Combo"))) return 23;
    if (Type == TEXT("SpinStep")) return 79;
    if (Type == TEXT("AttackTunableSpin")) return 86;
    if (Type == TEXT("ApproachTarget") || Type == TEXT("LeaveTarget") || Type == TEXT("SidewayMove")) return 78;
    return INDEX_NONE;
}
}

UGenichiroBrainComponent::UGenichiroBrainComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

void UGenichiroBrainComponent::BeginPlay()
{
    Super::BeginPlay();
    Character = CastChecked<ABattleCharacter>(GetOwner());
}

void UGenichiroBrainComponent::DiscardPlan()
{
    Queue.Reset();
    Running.Reset();
    PlayingSerial = INDEX_NONE;
    bReplan = false;
    ActivePattern = NAME_None;
}

void UGenichiroBrainComponent::ResetBrain()
{
    DiscardPlan();
    ScriptId = 0;
    bReady = false;
    LastAnimation = 0;
    if (Character && Character->bBoss && Character->CharacterData) EnsureScript();
}

bool UGenichiroBrainComponent::EnsureScript()
{
    const int32 Required = Character->Phase < 2 ? 710000 : 711000;
    if (Required != ScriptId)
    {
        DiscardPlan();
        ScriptId = Required;
        FString Error;
        bReady = Script.Initialize(Required, Seed, Error);
        if (!bReady)
        {
            UE_LOG(LogTemp, Error, TEXT("Genichiro %d could not initialize: %s"), Required, *Error);
        }
        else
        {
            GenichiroMoves::Prepare(*Character->CharacterData, Character->Phase);
        }
    }
    return bReady;
}

bool UGenichiroBrainComponent::CanThink() const
{
    if (!bEnabled || !Character || !Character->bBoss || !Character->Opponent || !Character->CharacterData) return false;
    const ABattleGameMode* GM = GetWorld()->GetAuthGameMode<ABattleGameMode>();
    if (!GM || !GM->bRoundStarted || GM->bWon || GM->IsTransitioning()) return false;
    const auto State = Character->Combat->State;
    const auto EnemyState = Character->Opponent->Combat->State;
    return State != EBattleState::Dead && State != EBattleState::DeathblowReady &&
        State != EBattleState::Paired && State != EBattleState::Transition && State != EBattleState::Victory &&
        EnemyState != EBattleState::Dead && EnemyState != EBattleState::Paired;
}

float UGenichiroBrainComponent::FreeDistance(const FVector& Direction, float DistanceCm) const
{
    FHitResult Hit;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(GenichiroSpace), false, Character);
    Params.AddIgnoredActor(Character->Opponent);
    const FVector Start = Character->GetActorLocation();
    const float Radius = Character->GetCapsuleComponent()->GetScaledCapsuleRadius();
    const bool bHit = GetWorld()->SweepSingleByChannel(Hit, Start, Start + Direction.GetSafeNormal2D() * DistanceCm,
        FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(Radius), Params);
    return bHit ? Hit.Distance : DistanceCm;
}

bool UGenichiroBrainComponent::IsSpaceClear(const FVector& Direction, float DistanceCm) const
{
    return Character && FreeDistance(Direction, DistanceCm) >= DistanceCm;
}

FGenichiroInput UGenichiroBrainComponent::Snapshot() const
{
    FGenichiroInput Input;
    const auto* Enemy = Character->Opponent.Get();
    const auto* SelfCombat = Character->Combat.Get();
    const auto* EnemyCombat = Enemy->Combat.Get();
    Input.Now = GetWorld()->GetTimeSeconds();
    Input.Distance = Character->DistanceToOpponent() * .01f;
    Input.SelfAngle = RelativeYaw(*Character, *Enemy);
    Input.EnemyAngle = RelativeYaw(*Enemy, *Character);
    Input.SelfRadius = .5f; // Ashina Castle NPCParam 71001000 and 71100000.
    Input.EnemyRadius = Enemy->GetCapsuleComponent()->GetScaledCapsuleRadius() * .01f;
    Input.SelfHpRate = SelfCombat->Health / FMath::Max(1.f, SelfCombat->MaxHealth);
    Input.EnemyHpRate = EnemyCombat->Health / FMath::Max(1.f, EnemyCombat->MaxHealth);
    Input.SelfSpRate = 1.f - FMath::Clamp(SelfCombat->Posture / FMath::Max(1.f, SelfCombat->MaxPosture), 0.f, 1.f);
    Input.EnemySpRate = 1.f - FMath::Clamp(EnemyCombat->Posture / FMath::Max(1.f, EnemyCombat->MaxPosture), 0.f, 1.f);
    Input.SelfSp = Input.SelfSpRate * (ScriptId == 710000 ? 660.f : 900.f);
    Input.Ninsatsu = Character->Phase == 0 ? 2 : 1;
    Input.bAttacking = SelfCombat->State == EBattleState::Attacking;
    Input.bGuarding = SelfCombat->IsScriptGuarding();
    SelfCombat->CollectScriptEffects(Input.SelfEffects);
    EnemyCombat->CollectScriptEffects(Input.EnemyEffects);
    const FVector TargetForward = (Enemy->GetActorLocation() - Character->GetActorLocation()).GetSafeNormal2D();
    Input.SpaceDistance = [this, TargetForward](float Angle, float Metres)
    {
        return .01f * FreeDistance(TargetForward.RotateAngleAxis(Angle, FVector::UpVector), Metres * 100.f);
    };
    return Input;
}

void UGenichiroBrainComponent::Evaluate(const FGenichiroInput& Input, bool bInterrupt)
{
    TArray<FGenichiroGoal> Operations;
    FString Error;
    if (!Script.Run(Input, bInterrupt, Operations, Error))
    {
        UE_LOG(LogTemp, Error, TEXT("Genichiro %d script call failed: %s"), ScriptId, *Error);
        bReady = false;
        DiscardPlan();
        return;
    }
    if (!bInterrupt && Script.SelectedSlot() > 0)
        ActivePattern = SlotName(Script.SelectedKengeki(), Script.SelectedSlot());
    // A kengeki ClearSubGoal replaces the AI queue. The HKS guard/bound reaction
    // is already playing and accepts that queue through its own TAE cancel windows.
    const bool bKeepClash = !bInterrupt && !Running.IsSet() && PlayingSerial != INDEX_NONE;
    bool bCancelNativeMove = false;
    for (FGenichiroGoal& Op : Operations)
    {
        if (Op.Type == TEXT("Clear"))
        {
            Queue.Reset();
            Running.Reset();
            if (!bKeepClash)
            {
                PlayingSerial = INDEX_NONE;
                bCancelNativeMove = true;
            }
        }
        else if (Op.Type == TEXT("Replan"))
            bReplan = true;
        else
            Queue.Add(MoveTemp(Op));
    }
    // Stopping a montage can dispatch the falling edge of another observed effect.
    // Publish this call's whole queue before that nested interrupt can replace it.
    if (bCancelNativeMove) Character->Combat->CancelScriptMove();
}

void UGenichiroBrainComponent::OnScriptEvent(FName Kind, int32 EffectId, bool bFromOpponent)
{
    if (!CanThink() || !EnsureScript()) return;
    const bool bActivated = Kind == TEXT("ActivateSpecialEffect");
    const bool bDeactivated = Kind == TEXT("InactivateSpecialEffect");
    if ((bActivated || bDeactivated) && !Script.Observes(!bFromOpponent, EffectId)) return;
    FGenichiroInput Input = Snapshot();
    Input.ActiveEffect = bActivated ? EffectId : 0;
    Input.InactiveEffect = bDeactivated ? EffectId : 0;
    Input.bParry = Kind == TEXT("ParryTiming");
    Input.bShot = Kind == TEXT("ShootImpact");
    Input.bShoot = Kind == TEXT("Shoot");
    Input.bUseItem = Kind == TEXT("UseItem");
    Evaluate(Input, true);
    if (bReady) PumpGoals(0.f);
}

void UGenichiroBrainComponent::OnScriptClash()
{
    if (!CanThink() || !EnsureScript()) return;
    // The native clash reaction has already replaced the previous montage.
    DiscardPlan();
    const int32 Action = GenichiroMoves::AnimationId(Character->Combat->ActiveMoveId);
    if (Action >= 8400 && Action < 8800)
    {
        PlayingSerial = Character->Combat->AttackSerial;
        LastMoveTime = Character->Combat->MoveTime;
    }
    Evaluate(Snapshot(), false);
    if (bReady) PumpGoals(0.f);
}

void UGenichiroBrainComponent::OnPlayerHealing() { OnScriptEvent(TEXT("UseItem")); }
void UGenichiroBrainComponent::OnClash(EBattleResult Result, bool bBossWasDefender)
{
    if (Result == EBattleResult::Block || Result == EBattleResult::Deflect) OnScriptClash();
}
bool UGenichiroBrainComponent::WantsToGuard() const
{
    return bEnabled && Character && Character->Combat->IsScriptGuarding();
}
bool UGenichiroBrainComponent::WantsToDeflect() const
{
    return bEnabled && Character && Character->Combat->IsScriptDeflecting();
}

TArray<FBattlePattern> UGenichiroBrainComponent::GetEligiblePatterns() const
{
    TArray<FBattlePattern> Out;
    if (!bReady) return Out;
    const auto& Weights = Script.Weights();
    for (int32 Slot = 1; Slot < Weights.Num(); ++Slot)
    {
        if (Weights[Slot] <= 0) continue;
        FBattlePattern& Candidate = Out.AddDefaulted_GetRef();
        Candidate.Id = SlotName(Script.SelectedKengeki(), Slot);
        Candidate.Weight = static_cast<float>(Weights[Slot]);
    }
    return Out;
}

void UGenichiroBrainComponent::CompleteGoal(bool bSucceeded)
{
    if (bSucceeded && Running.IsSet())
        Script.GoalSucceeded(Running.GetValue(), GetWorld()->GetTimeSeconds());
    Running.Reset();
    PlayingSerial = INDEX_NONE;
}

void UGenichiroBrainComponent::OnScriptMoveFinished(int32 AttackSerial)
{
    if (PlayingSerial == AttackSerial) CompleteGoal(true);
}

bool UGenichiroBrainComponent::UpdateLocomotion(const FGenichiroGoal& Goal, float DeltaTime)
{
    const bool bTimedOut = GetWorld()->GetTimeSeconds() >= GoalEnds;
    if (Goal.Type == TEXT("Wait")) return bTimedOut;
    Character->FaceOpponent(DeltaTime);
    if (Goal.Type == TEXT("Turn"))
        return bTimedOut || FMath::Abs(RelativeYaw(*Character, *Character->Opponent)) <= Argument(Goal, 2, 45);
    const bool bApproach = Goal.Type == TEXT("ApproachTarget");
    const bool bLeave = Goal.Type == TEXT("LeaveTarget");
    const double Arg2 = Argument(Goal, 2);
    const float Distance = Character->DistanceToOpponent();
    if (bTimedOut || (bApproach && Distance <= Arg2 * 100.) || (bLeave && Distance >= Arg2 * 100.))
        return true;
    const FVector Toward = (Character->Opponent->GetActorLocation() - Character->GetActorLocation()).GetSafeNormal2D();
    FVector Direction = bLeave ? -Toward : Toward;
    if (Goal.Type == TEXT("SidewayMove"))
        Direction = FVector::CrossProduct(FVector::UpVector, Toward) * (Arg2 == 1. ? 1.f : -1.f);
    const bool bRun = (bApproach || bLeave) && Argument(Goal, 4, 1.) == 0.;
    auto* Movement = Character->GetCharacterMovement();
    Movement->MaxWalkSpeed = bRun ? Character->CharacterData->SprintSpeed : Character->CharacterData->WalkSpeed;
    if (DeltaTime > 0.f && IsSpaceClear(Direction, Movement->MaxWalkSpeed * DeltaTime))
        Character->AddMovementInput(Direction);
    return false;
}

void UGenichiroBrainComponent::PumpGoals(float DeltaTime)
{
    if (bPumping) return;
    TGuardValue<bool> PumpGuard(bPumping, true);
    auto* Combat = Character->Combat.Get();
    if (PlayingSerial != INDEX_NONE)
    {
        if (Combat->AttackSerial == PlayingSerial && !Combat->ActiveMoveId.IsNone())
        {
            const int32 Gate = Queue.IsEmpty() ? INDEX_NONE : QueuedActionGate(Queue[0].Type);
            const int32 Action = Running.IsSet() ? LastAnimation : GenichiroMoves::AnimationId(Combat->ActiveMoveId);
            const bool bCanChain = Gate != INDEX_NONE && GenichiroMoves::CanChain(
                Character->Phase, Action, Gate, LastMoveTime, Combat->MoveTime);
            LastMoveTime = Combat->MoveTime;
            if (!bCanChain) return;
            CompleteGoal(true);
            Combat->CancelScriptMove();
        }
        else
        {
            CompleteGoal(false); // A different move or stagger replaced it.
            Queue.Reset();
        }
    }
    while (Running.IsSet() || !Queue.IsEmpty())
    {
        if (!Running.IsSet())
        {
            if (Combat->State != EBattleState::Free) return;
            Running.Emplace(MoveTemp(Queue[0]));
            Queue.RemoveAt(0);
            GoalEnds = GetWorld()->GetTimeSeconds() + Argument(Running.GetValue(), 0);
            if (!IsLocomotion(Running->Type))
            {
                const int32 Action = static_cast<int32>(Argument(Running.GetValue(), 1));
                const FName Id = GenichiroMoves::Resolve(*Character->CharacterData, Character->Phase, Action);
                const FString Type = Running->Type;
                if (Id.IsNone() || !Combat->StartMove(Id))
                {
                    UE_LOG(LogTemp, Warning, TEXT("Genichiro %d could not start %s, action %d"), ScriptId, *Type, Action);
                    CompleteGoal(false);
                    Queue.Reset();
                    return;
                }
                // A frame-zero effect may already have cleared this subgoal.
                if (!Running.IsSet() || Combat->ActiveMoveId != Id) return;
                PlayingSerial = Combat->AttackSerial;
                LastAnimation = Action;
                LastMoveTime = 0.f;
                Script.AnimationStarted(Action, GetWorld()->GetTimeSeconds());
                Script.GoalStarted(Running.GetValue(), GetWorld()->GetTimeSeconds());
                return;
            }
            Script.GoalStarted(Running.GetValue(), GetWorld()->GetTimeSeconds());
        }
        if (Combat->State != EBattleState::Free || !UpdateLocomotion(Running.GetValue(), DeltaTime)) return;
        CompleteGoal(true);
    }
}

void UGenichiroBrainComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Tick)
{
    Super::TickComponent(DeltaTime, TickType, Tick);
    if (!CanThink() || Character->HitPauseRemaining > 0.f || !EnsureScript()) return;
    if (bReplan)
    {
        DiscardPlan();
        Evaluate(Snapshot(), false);
    }
    else if (!Running.IsSet() && Queue.IsEmpty() && Character->Combat->State == EBattleState::Free)
        Evaluate(Snapshot(), false);
    if (bReady) PumpGoals(DeltaTime);
}
