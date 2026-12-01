#include "BattleCombatComponent.h"
#include "BattleCharacter.h"
#include "BattleGameMode.h"
#include "BattleProjectile.h"
#include "GenichiroBrainComponent.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"
#include "Engine/World.h"

UBattleCombatComponent::UBattleCombatComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UBattleCombatComponent::BeginPlay()
{
    Super::BeginPlay();
    Character = CastChecked<ABattleCharacter>(GetOwner());
    PreviousMeshTransform = Character->GetMesh()->GetComponentTransform();
}

void UBattleCombatComponent::Initialize(UBattleCharacterData* InData, bool bResetResources)
{
    Character = Cast<ABattleCharacter>(GetOwner());
    Data = InData;
    if (!Data) return;
    StopMove(0.f);
    MaxHealth = Data->MaxHealth;
    MaxPosture = Data->MaxPosture;
    Health = MaxHealth;
    Posture = 0.f;
    State = EBattleState::Free;
    StateEnds = -1.;
    bGuardHeld = bHasLightning = false;
    GuardPresses.Reset();
    BufferedUntil = -1.;
    ComboIndex = 0;
    if (bResetResources) { Gourds = 5; Revives = 1; }
    OnVitalsChanged.Broadcast(Health, Posture);
}

const FBattleMove* UBattleCombatComponent::GetActiveMove() const
{
    return Data && !ActiveMoveId.IsNone() ? Data->Moves.Find(ActiveMoveId) : nullptr;
}

bool UBattleCombatComponent::CanAct() const
{
    if (State == EBattleState::Free) return true;
    const FBattleMove* M = GetActiveMove();
    return State == EBattleState::Attacking && M && MoveTime >= M->CancelAt;
}

bool UBattleCombatComponent::CanMove() const
{
    return State == EBattleState::Free || State == EBattleState::Dodging;
}

bool UBattleCombatComponent::IsGuarding() const
{
    if (Character && Character->bBoss) return IsScriptGuarding();
    if (State != EBattleState::Free && !CanAct()) return false;
    // A tap commits to the short deflect animation even if the key is released
    // before impact; held guard continues after that window.
    const double GuardAge=GetWorld()->GetTimeSeconds()-GuardStarted;
    return bGuardHeld || (GuardAge>=0. && GuardAge<=GuardWindow);
}

bool UBattleCombatComponent::IsDeflecting() const
{
    if (!IsGuarding()) return false;
    if (Character && Character->bBoss) return IsScriptDeflecting();
    const double Age = GetWorld()->GetTimeSeconds() - GuardStarted;
    return Age >= 0. && Age <= GuardWindow;
}

bool UBattleCombatComponent::IsInvulnerable() const
{
    if (GetWorld()->GetTimeSeconds() < ReviveInvulnerableUntil) return true;
    const FBattleMove* M = GetActiveMove();
    return M && M->InvulnerableStart >= 0.f && MoveTime >= M->InvulnerableStart && MoveTime <= M->InvulnerableEnd;
}

float UBattleCombatComponent::GetMoveProgress() const
{
    const FBattleMove* M = GetActiveMove();
    return M ? FMath::Clamp(MoveTime / FMath::Max(M->Duration, .001f), 0.f, 1.f) : 0.f;
}

void UBattleCombatComponent::SetGuard(bool bPressed)
{
    if (bPressed == bGuardHeld) return;
    bGuardHeld = bPressed;
    if (!bPressed) return;
    const double Now = GetWorld()->GetTimeSeconds();
    GuardPresses.RemoveAll([Now](double T) { return Now - T > .9; });
    GuardPresses.Add(Now);
    GuardStarted = Now;
    GuardWindow = BattleRules::DeflectWindow(GuardPresses.Num());
    const FBattleMove* M = GetActiveMove();
    const bool bEarlyCancel = State == EBattleState::Attacking && M && MoveTime < .19f && !M->Windows.IsEmpty() && MoveTime < M->Windows[0].Start;
    if (CanAct() || bEarlyCancel)
    {
        StopMove(.07f);
        State = EBattleState::Free;
        BufferedUntil = -1.;
    }
}

void UBattleCombatComponent::SetState(EBattleState NewState, float Duration)
{
    State = NewState;
    StateEnds = Duration > 0.f ? GetWorld()->GetTimeSeconds() + Duration : -1.;
}

bool UBattleCombatComponent::StartMove(FName MoveId, bool bForce)
{
    if (!Data || !Character || (!bForce && !CanAct())) return false;
    const FBattleMove* M = Data->Moves.Find(MoveId);
    if (!M || !M->Montage) return false;
    UAnimInstance* Anim = Character->GetMesh()->GetAnimInstance();
    if (!Anim) return false;
    const int32 PreviousSerial = AttackSerial;
    StopMove(.07f);
    // Falling edges from the old montage can start a new one, including the same ID.
    if (AttackSerial != PreviousSerial) return false;
    M = Data->Moves.Find(MoveId);
    if (!M || !M->Montage) return false;
    ActiveMoveId = MoveId;
    MoveTime = PreviousMoveTime = 0.f;
    const int32 StartedSerial = ++AttackSerial;
    State = M->State;
    StateEnds = -1.;
    bEffectApplied = bJumpApplied = false;
    FiredProjectiles.Reset(); PlayedCues.Reset(); HitTargets.Reset();
    PreviousMeshTransform = Character->GetMesh()->GetComponentTransform();
    Anim->SetRootMotionMode(ERootMotionMode::RootMotionFromMontagesOnly);
    if (Anim->Montage_Play(M->Montage, M->PlayRate) <= 0.f)
    {
        ActiveMoveId = NAME_None; State = EBattleState::Free; return false;
    }
    StartScriptTimeline(*M);
    if (AttackSerial != StartedSerial || ActiveMoveId != MoveId) return true;
    M = GetActiveMove();
    if (!M) return true;
    if (M->State != EBattleState::Dodging) Character->GetCharacterMovement()->StopMovementImmediately();
    const bool bLegacyPeril = M->PerilAt == -1.f && (M->Attack == EBattleAttack::Thrust || M->Attack == EBattleAttack::Sweep
        || M->Attack == EBattleAttack::Lightning || M->Attack == EBattleAttack::Grab || M->Attack == EBattleAttack::GuardableGrab);
    if (M->PerilAt == 0.f || bLegacyPeril) PlayPerilCue();
    return true;
}

void UBattleCombatComponent::PlayPerilCue()
{
    if (!Character->bBoss || State != EBattleState::Attacking) return;
    if (ABattleGameMode* GM = GetWorld()->GetAuthGameMode<ABattleGameMode>()) GM->SetAnnouncement(FText::FromString(TEXT("危")), .8f);
    if (Data->PerilousSound) UGameplayStatics::PlaySoundAtLocation(this, Data->PerilousSound, Character->GetActorLocation(), .45f);
}

void UBattleCombatComponent::StopMove(float BlendOut)
{
    if (Character && Character->GetMesh()->GetAnimInstance()) Character->GetMesh()->GetAnimInstance()->Montage_Stop(BlendOut);
    ActiveMoveId = NAME_None;
    HitTargets.Reset(); FiredProjectiles.Reset(); PlayedCues.Reset();
    MoveTime = PreviousMoveTime = 0.f;
    StopScriptTimeline();
}

void UBattleCombatComponent::BufferAttack()
{
    const double Now = GetWorld()->GetTimeSeconds();
    if (CanAct())
    {
        if (Now - LastAttackEnded > .8 && State == EBattleState::Free) ComboIndex = 0;
        static const FName Slashes[] = { "Slash1", "Slash2", "Slash3" };
        const FName Id = Slashes[ComboIndex % 3];
        if (StartMove(Id)) { ComboIndex = (ComboIndex + 1) % 3; BufferedUntil = -1.; }
    }
    else if (State == EBattleState::Attacking)
    {
        const FBattleMove* M = GetActiveMove();
        if (M && MoveTime >= M->BufferAt) BufferedUntil = Now + InputBufferSeconds;
    }
}

bool UBattleCombatComponent::TryDodge(const FVector& Direction)
{
    if (!CanAct() || !Character->GetCharacterMovement()->IsMovingOnGround()) return false;
    DodgeDirection = Direction.GetSafeNormal2D();
    if (DodgeDirection.IsNearlyZero()) DodgeDirection = Character->GetActorForwardVector();
    const FVector Forward = Character->GetActorForwardVector();
    const FVector Right = Character->GetActorRightVector();
    bForwardDodge = FVector::DotProduct(DodgeDirection, Forward) > .5f;
    const float Side = FVector::DotProduct(DodgeDirection, Right);
    const FName Id = FMath::Abs(Side) > .65f ? (Side > 0.f ? FName("DodgeRight") : FName("DodgeLeft")) : (bForwardDodge ? FName("DodgeForward") : FName("DodgeBack"));
    if (!StartMove(Id)) return false;
    bGuardHeld = false;
    BufferedUntil = -1.;
    return true;
}

bool UBattleCombatComponent::TryHeal()
{
    if (!CanAct() || Gourds <= 0 || Health >= MaxHealth || !Character->GetCharacterMovement()->IsMovingOnGround()) return false;
    if (!StartMove("Heal")) return false;
    bGuardHeld = false;
    if (!Character->bBoss) SendScriptEvent(TEXT("UseItem"));
    return true;
}

bool UBattleCombatComponent::TryRevive()
{
    if (Character->bBoss || State != EBattleState::Dead || Revives <= 0) return false;
    --Revives;
    Health = MaxHealth * .5f;
    Posture = 0.f;
    bHasLightning = false;
    ReviveInvulnerableUntil = GetWorld()->GetTimeSeconds() + 2.5;
    SetState(EBattleState::Free);
    if (!StartMove("Revive", true)) SetState(EBattleState::Free);
    OnVitalsChanged.Broadcast(Health, Posture);
    return true;
}

bool UBattleCombatComponent::TryLightningReturn()
{
    if (!bHasLightning || !Character->IsElevated() || State == EBattleState::Dead || State == EBattleState::Paired) return false;
    if (!StartMove("LightningReturn", true)) return false;
    bHasLightning = false;
    LightningExpires = -1.;
    return true;
}

FBattleDefense UBattleCombatComponent::GetDefense(const ABattleCharacter* Attacker) const
{
    FBattleDefense D;
    D.bCanReceive = Health > 0.f && State != EBattleState::Dead && State != EBattleState::Paired && State != EBattleState::Transition && State != EBattleState::Victory && State != EBattleState::DeathblowReady;
    D.bFacing = !Attacker || Character->IsFacing(Attacker);
    D.bGuarding = IsGuarding();
    D.bDeflecting = IsDeflecting();
    D.bInvulnerable = IsInvulnerable();
    D.bAirborne = Character->IsElevated();
    D.bMikiri = !Character->bBoss && State == EBattleState::Dodging && bForwardDodge && MoveTime <= .34f;
    return D;
}

EBattleResult UBattleCombatComponent::ReceiveAttack(ABattleCharacter* Attacker, EBattleAttack Attack, float Damage, float PostureDamage, FVector Location)
{
    EBattleResult Result = BattleRules::Resolve(Attack, GetDefense(Attacker));
    if (Character->bBoss && Attacker && !Attacker->bBoss && Attack == EBattleAttack::Lightning && GetDefense(Attacker).bCanReceive)
        Result = EBattleResult::Hit;
    if (Result == EBattleResult::Mikiri)
    {
        ABattleGameMode* GM = GetWorld()->GetAuthGameMode<ABattleGameMode>();
        if (!GM || !GM->TryMikiri(Attacker)) Result = EBattleResult::Hit;
    }
    if (Result == EBattleResult::Miss || Result == EBattleResult::JumpAvoid) return Result;
    LastImpactTime = GetWorld()->GetTimeSeconds();
    switch (Result)
    {
    case EBattleResult::Deflect:
        AddPosture(PostureDamage * .3f, false);
        if (Attacker) Attacker->Combat->AddPosture(PostureDamage * 1.05f, true);
        if (!Character->bBoss) GuardPresses.Reset();
        break;
    case EBattleResult::Block:
        AddPosture(PostureDamage, true);
        if (Attacker) Attacker->Combat->AddPosture(PostureDamage * .15f, false);
        break;
    case EBattleResult::LightningCatch:
        bHasLightning = true;
        LightningExpires = GetWorld()->GetTimeSeconds() + 1.4;
        StopMove(.05f);
        SetState(EBattleState::Free);
        if (ABattleGameMode* GM = GetWorld()->GetAuthGameMode<ABattleGameMode>()) GM->SetAnnouncement(FText::FromString(TEXT("落地前按左键 · 雷返")), 1.4f);
        break;
    case EBattleResult::Hit:
    {
        Health = FMath::Max(0.f, Health - Damage);
        const bool bPostureBreak = Posture + PostureDamage * .5f >= MaxPosture;
        AddPosture(PostureDamage * .5f, true);
        if (Health <= 0.f)
        {
            if (Character->bBoss) EnterDeathblowReady(); else ForceDeath();
        }
        else if (!bPostureBreak && Attack == EBattleAttack::Lightning) Stagger(Character->bBoss ? 2.8f : 1.4f, "HitHeavy");
        else if (!bPostureBreak)
        {
            const FBattleMove* M = GetActiveMove();
            if (!M || M->bInterruptible || State != EBattleState::Attacking) Stagger(Character->bBoss ? .32f : .48f);
        }
        break;
    }
    default: break;
    }
    OnVitalsChanged.Broadcast(Health, Posture);
    EmitResult(Attacker, Result, Location);
    return Result;
}

void UBattleCombatComponent::EmitResult(ABattleCharacter* Attacker, EBattleResult Result, const FVector& Location)
{
    Character->PlayFeedback(Result, Location);
    if (Attacker)
    {
        if (Result == EBattleResult::Deflect || Result == EBattleResult::Hit)
        {
            Character->ApplyHitPause(Result == EBattleResult::Deflect ? .045f : .03f);
            Attacker->ApplyHitPause(Result == EBattleResult::Deflect ? .045f : .03f);
        }
    }
    OnCombatEvent.Broadcast(Attacker, Character, Result, Location);
}

void UBattleCombatComponent::AddPosture(float Amount, bool bMayBreak)
{
    if (State == EBattleState::Dead || State == EBattleState::Victory || State == EBattleState::DeathblowReady) return;
    Posture = FMath::Clamp(Posture + Amount, 0.f, MaxPosture);
    LastImpactTime = GetWorld()->GetTimeSeconds();
    if (Posture >= MaxPosture && bMayBreak)
    {
        if (Character->bBoss) EnterDeathblowReady();
        else { Posture = MaxPosture * .3f; Stagger(1.15f, "GuardBreak"); bGuardHeld = false; }
    }
    OnVitalsChanged.Broadcast(Health, Posture);
}

void UBattleCombatComponent::Stagger(float Seconds, FName Animation)
{
    if (State == EBattleState::Paired || State == EBattleState::DeathblowReady || State == EBattleState::Dead || State == EBattleState::Transition) return;
    StopMove(.06f);
    StartMove(Animation, true);
    SetState(EBattleState::Staggered, Seconds);
    BufferedUntil = -1.;
    Character->GetCharacterMovement()->StopMovementImmediately();
}

void UBattleCombatComponent::EnterDeathblowReady()
{
    StopMove(.08f);
    StartMove("GuardBreak", true);
    SetState(EBattleState::DeathblowReady, Health > 0.f ? DeathblowSeconds : 0.f);
    Character->GetCharacterMovement()->StopMovementImmediately();
    Character->Brain->DiscardPlan();
    if (ABattleGameMode* GM = GetWorld()->GetAuthGameMode<ABattleGameMode>()) GM->SetAnnouncement(FText::FromString(TEXT("忍杀 · 靠近后按左键")), 2.f);
}

void UBattleCombatComponent::ForceDeath()
{
    Health = 0.f;
    bHasLightning = bGuardHeld = false;
    StopMove(.08f);
    StartMove("Death", true);
    SetState(EBattleState::Dead);
    Character->ReleaseControls();
    Character->GetCharacterMovement()->StopMovementImmediately();
    if (Character->bBoss && Data && Data->DeathPhysics)
    {
        Character->GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Character->GetMesh()->SetPhysicsAsset(Data->DeathPhysics);
        Character->GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
        Character->GetMesh()->SetSimulatePhysics(true);
        Character->GetMesh()->AddImpulse(-Character->GetActorForwardVector()*6500.f);
    }
    if (!Character->bBoss)
        if (ABattleGameMode* GM = GetWorld()->GetAuthGameMode<ABattleGameMode>()) GM->EndForPlayerDeath();
    OnVitalsChanged.Broadcast(Health, Posture);
}

void UBattleCombatComponent::OnLanded()
{
    if (!bHasLightning) return;
    bHasLightning = false;
    ReceiveAttack(nullptr, EBattleAttack::Lightning, MaxHealth * .48f, 35.f, Character->GetActorLocation() + FVector(0,0,40));
}

bool UBattleCombatComponent::HasHitTarget(int32 Window, const AActor* Target) const
{
    const TSet<TWeakObjectPtr<AActor>>* Set = HitTargets.Find(Window);
    return Set && Set->Contains(const_cast<AActor*>(Target));
}

static FBattleBladeSample SampleBlade(const TArray<FBattleBladeSample>& Samples, float Time)
{
    if (Samples.IsEmpty()) return FBattleBladeSample();
    int32 L = 0, R = Samples.Num() - 1;
    while (L < R) { const int32 Mid = (L + R) / 2; if (Samples[Mid].Time < Time) L = Mid + 1; else R = Mid; }
    if (L == 0) return Samples[0];
    const FBattleBladeSample& A = Samples[L-1]; const FBattleBladeSample& B = Samples[L];
    const float T = FMath::Clamp((Time-A.Time) / FMath::Max(B.Time-A.Time, .00001f), 0.f, 1.f);
    FBattleBladeSample Result; Result.Time = Time; Result.Base = FMath::Lerp(A.Base, B.Base, T); Result.Tip = FMath::Lerp(A.Tip, B.Tip, T); return Result;
}

void UBattleCombatComponent::TraceWindow(int32 WindowIndex, float From, float To, const FBattleMove& Move)
{
    if (Move.Blade.IsEmpty() || To < From) return;
    const FBattleWindow& Window = Move.Windows[WindowIndex];
    const EBattleAttack Attack = Window.bOverrideAttack ? Window.Attack : Move.Attack;
    const int32 Serial = AttackSerial;
    const FTransform CurrentMesh = Character->GetMesh()->GetComponentTransform();
    const int32 Steps = FMath::Clamp(FMath::CeilToInt((To-From) * 120.f), 1, 32);
    FCollisionQueryParams Params(SCENE_QUERY_STAT(BattleBlade), false, Character);
    for (int32 Step=0; Step<Steps; ++Step)
    {
        const float T0=FMath::Lerp(From,To,float(Step)/Steps), T1=FMath::Lerp(From,To,float(Step+1)/Steps);
        const FBattleBladeSample A=SampleBlade(Move.Blade,T0), B=SampleBlade(Move.Blade,T1);
        const float FrameA=FMath::Clamp((T0-PreviousMoveTime)/FMath::Max(MoveTime-PreviousMoveTime,.00001f),0.f,1.f);
        const float FrameB=FMath::Clamp((T1-PreviousMoveTime)/FMath::Max(MoveTime-PreviousMoveTime,.00001f),0.f,1.f);
        FTransform TransformA,TransformB; TransformA.Blend(PreviousMeshTransform,CurrentMesh,FrameA); TransformB.Blend(PreviousMeshTransform,CurrentMesh,FrameB);
        for (int32 Point=0; Point<=7; ++Point)
        {
            const float Alpha=float(Point)/7.f;
            const FVector P0=TransformA.TransformPosition(FMath::Lerp(A.Base,A.Tip,Alpha));
            const FVector P1=TransformB.TransformPosition(FMath::Lerp(B.Base,B.Tip,Alpha));
            TArray<FHitResult> Hits;
            GetWorld()->SweepMultiByChannel(Hits,P0,P1,FQuat::Identity,ECC_Pawn,FCollisionShape::MakeSphere(10.f),Params);
            for (const FHitResult& Hit:Hits)
            {
                ABattleCharacter* Target=Cast<ABattleCharacter>(Hit.GetActor());
                if (!Target || Target==Character || Target->bBoss==Character->bBoss || HasHitTarget(WindowIndex,Target)) continue;
                HitTargets.FindOrAdd(WindowIndex).Add(Target);
                const int64 AttackKey = ScriptTimelineKey;
                const EBattleResult Result = Target->Combat->ReceiveAttack(Character,Attack,Move.Damage,Move.Posture,Hit.ImpactPoint);
                ResolveScriptClash(*Target->Combat, Result, AttackKey, T0);
                // A clash may start a paired action or a posture break on this attacker.
                if (AttackSerial!=Serial || State!=EBattleState::Attacking) return;
            }
        }
    }
}

void UBattleCombatComponent::FireProjectile(const FBattleMove& Move, int32 ProjectileIndex)
{
    ABattleCharacter* Target=Character->Opponent;
    if (!Target || Target->Combat->State==EBattleState::Dead) return;
    const FVector Spawn=Character->GetActorLocation()+Character->GetActorForwardVector()*70.f+FVector(0,0,40.f);
    const FVector Aim=Target->GetActorLocation()+FVector(0,0,10.f);
    FActorSpawnParameters Params; Params.Owner=Character; Params.Instigator=Character; Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    if (ABattleProjectile* Projectile=GetWorld()->SpawnActor<ABattleProjectile>(ABattleProjectile::StaticClass(),Spawn,(Aim-Spawn).Rotation(),Params))
    {
        const EBattleAttack LegacyType = Move.Attack == EBattleAttack::Lightning ? EBattleAttack::Lightning : EBattleAttack::Arrow;
        const EBattleAttack Type = Move.ProjectileTypes.IsValidIndex(ProjectileIndex) ? Move.ProjectileTypes[ProjectileIndex] : LegacyType;
        Projectile->Launch(Character,(Aim-Spawn).GetSafeNormal(),Type,Move.Damage,Move.Posture);
        if (!Character->bBoss) SendScriptEvent(TEXT("Shoot"));
    }
}

void UBattleCombatComponent::UpdateMove(float DeltaTime)
{
    const FBattleMove* M=GetActiveMove();
    if (!M || !Character || Character->HitPauseRemaining>0.f) return;
    if (State==EBattleState::Dead || State==EBattleState::DeathblowReady || State==EBattleState::Paired || State==EBattleState::Transition || State==EBattleState::Victory) return;
    PreviousMoveTime=MoveTime;
    MoveTime+=DeltaTime*M->PlayRate;
    const int32 Serial=AttackSerial;
    AdvanceScriptTimeline(PreviousMoveTime, MoveTime);
    if (AttackSerial != Serial || ActiveMoveId.IsNone()) return;
    if (State==EBattleState::Attacking)
    {
        if (PreviousMoveTime < M->PerilAt && MoveTime >= M->PerilAt) PlayPerilCue();
        for (int32 I=0;I<M->Windows.Num();++I)
        {
            const FBattleWindow& W=M->Windows[I];
            if (BattleRules::CrossesWindow(PreviousMoveTime,MoveTime,W)) TraceWindow(I,FMath::Max(PreviousMoveTime,W.Start),FMath::Min(MoveTime,W.End),*M);
            if (AttackSerial!=Serial || State!=EBattleState::Attacking) return;
        }
        for (int32 I=0;I<M->Projectiles.Num();++I)
            if (!FiredProjectiles.Contains(I) && MoveTime>=M->Projectiles[I]) { FiredProjectiles.Add(I); FireProjectile(*M, I); }
    }
    if (M->JumpAt>=0.f && !bJumpApplied && MoveTime>=M->JumpAt)
    {
        bJumpApplied=true;
        Character->LaunchCharacter(FVector(0,0,460.f),false,true);
    }
    if (State==EBattleState::Healing && M->EffectAt>=0.f && !bEffectApplied && MoveTime>=M->EffectAt)
    {
        bEffectApplied=true;
        if (Gourds>0) { --Gourds; Health=FMath::Min(MaxHealth,Health+MaxHealth*.45f); OnVitalsChanged.Broadcast(Health,Posture); }
    }
    for (int32 I=0;I<M->Cues.Num();++I)
    {
        const FBattleCue& Cue=M->Cues[I];
        if (PlayedCues.Contains(I) || MoveTime<Cue.Time) continue;
        PlayedCues.Add(I);
        if (Cue.Sound) UGameplayStatics::PlaySoundAtLocation(this,Cue.Sound,Character->GetActorLocation(),.5f);
        if (Cue.Effect) UNiagaraFunctionLibrary::SpawnSystemAttached(Cue.Effect,Character->GetMesh(),Cue.Socket,FVector::ZeroVector,FRotator::ZeroRotator,EAttachLocation::SnapToTarget,true);
    }
    PreviousMeshTransform=Character->GetMesh()->GetComponentTransform();
    const double Now=GetWorld()->GetTimeSeconds();
    if (!Character->bBoss && State==EBattleState::Attacking && MoveTime>=M->CancelAt && BufferedUntil>=Now)
    { BufferAttack(); return; }
    if (MoveTime>=M->Duration && State!=EBattleState::Staggered) FinishMove();
}

void UBattleCombatComponent::FinishMove()
{
    const bool bAttack=State==EBattleState::Attacking;
    const int32 FinishedSerial = AttackSerial;
    StopMove(.12f);
    if (AttackSerial != FinishedSerial) return;
    State=EBattleState::Free;
    StateEnds=-1.;
    if (Character->bBoss) Character->Brain->OnScriptMoveFinished(FinishedSerial);
    if (bAttack) { ++CompletedAttacks; LastAttackEnded=GetWorld()->GetTimeSeconds(); }
    if (!Character->bBoss && BufferedUntil>=GetWorld()->GetTimeSeconds()) BufferAttack();
}

void UBattleCombatComponent::UpdatePosture(float DeltaTime)
{
    if (!Data || Posture<=0.f || State!=EBattleState::Free || GetWorld()->GetTimeSeconds()-LastImpactTime < (IsGuarding()?.4:1.2)) return;
    Posture=FMath::Max(0.f,Posture-BattleRules::RecoveryRate(Health/MaxHealth,Data->PostureRecovery,IsGuarding())*DeltaTime);
    OnVitalsChanged.Broadcast(Health,Posture);
}

void UBattleCombatComponent::TickComponent(float DeltaTime,ELevelTick TickType,FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime,TickType,ThisTickFunction);
    if (!Character || !Data) return;
    const double Now=GetWorld()->GetTimeSeconds();
    if (bHasLightning && LightningExpires>0. && Now>=LightningExpires) OnLanded();
    if (StateEnds>0. && Now>=StateEnds)
    {
        if (State==EBattleState::DeathblowReady) Posture=MaxPosture*.6f;
        if (State==EBattleState::Staggered || State==EBattleState::DeathblowReady) { StopMove(.12f); SetState(EBattleState::Free); }
        StateEnds=-1.;
    }
    UpdateMove(DeltaTime);
    UpdatePosture(DeltaTime);
}
