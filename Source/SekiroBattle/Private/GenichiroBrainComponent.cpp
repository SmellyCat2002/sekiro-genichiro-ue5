#include "GenichiroBrainComponent.h"
#include "BattleCharacter.h"
#include "BattleCombatComponent.h"
#include "BattleGameMode.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"
#include "Engine/World.h"

UGenichiroBrainComponent::UGenichiroBrainComponent()
{
    PrimaryComponentTick.bCanEverTick=true;
    PrimaryComponentTick.TickGroup=TG_PrePhysics;
}

void UGenichiroBrainComponent::BeginPlay()
{
    Super::BeginPlay();
    Character=CastChecked<ABattleCharacter>(GetOwner());
    ResetBrain();
}

void UGenichiroBrainComponent::ResetBrain()
{
    if (!Character) Character=Cast<ABattleCharacter>(GetOwner());
    Random.Initialize(Seed+(Character?Character->Phase*101:0));
    Queue.Reset(); LastPatternTime.Reset(); ActivePattern=NAME_None;
    ConsecutiveClashes=0;
    ThinkAt=GetWorld()->GetTimeSeconds()+.65;
    CounterUntil=0.; MedicineReactionAt=-1.; LastMedicineReaction=-100.;
    bGuardNext=true; bDeflectNext=false;
}

bool UGenichiroBrainComponent::WantsToGuard() const
{
    return bEnabled && Character && Character->bBoss && Character->Opponent && Character->IsFacing(Character->Opponent) && bGuardNext;
}
bool UGenichiroBrainComponent::WantsToDeflect() const { return WantsToGuard() && bDeflectNext; }

bool UGenichiroBrainComponent::IsSpaceClear(const FVector& Direction,float Distance) const
{
    if (!Character) return false;
    FHitResult Hit;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(BattleAISpace),false,Character);
    if (Character->Opponent) Params.AddIgnoredActor(Character->Opponent);
    const FVector From=Character->GetActorLocation();
    return !GetWorld()->SweepSingleByChannel(Hit,From,From+Direction.GetSafeNormal2D()*Distance,FQuat::Identity,ECC_Visibility,FCollisionShape::MakeSphere(34.f),Params);
}

TArray<FBattlePattern> UGenichiroBrainComponent::GetEligiblePatterns() const
{
    TArray<FBattlePattern> Out;
    if (!Character || !Character->CharacterData || !Character->Opponent) return Out;
    const float Distance=Character->DistanceToOpponent();
    const double Now=GetWorld()->GetTimeSeconds();
    for (const FBattlePattern& P:Character->CharacterData->Patterns)
    {
        if (Character->Phase<P.MinPhase || Character->Phase>P.MaxPhase || Distance<P.MinDistance || Distance>P.MaxDistance || P.Moves.IsEmpty()) continue;
        bool bValid=true;
        for (FName Id:P.Moves) if (!Character->CharacterData->Moves.Contains(Id)) { bValid=false; break; }
        if (!bValid) continue;
        FBattlePattern Copy=P;
        if (const double* Last=LastPatternTime.Find(P.Id)) if (Now-*Last<P.Cooldown) Copy.Weight=FMath::Min(Copy.Weight,1.f);
        if (P.Id==FName("RetreatBow") && !IsSpaceClear(-Character->GetActorForwardVector(),300.f)) continue;
        if (P.Id==FName("LongCombo") && Character->Combat->Posture>Character->Combat->MaxPosture*.8f) Copy.Weight*=.45f;
        if (Copy.Weight>0.f) Out.Add(Copy);
    }
    return Out;
}

void UGenichiroBrainComponent::BeginPattern(const FBattlePattern& Pattern)
{
    ActivePattern=Pattern.Id;
    Queue=Pattern.Moves;
    LastPatternTime.Add(Pattern.Id,GetWorld()->GetTimeSeconds());
    bGuardNext=true;
    bDeflectNext=false;
    ExecuteNext();
}

bool UGenichiroBrainComponent::ExecuteNext()
{
    if (!Character || Queue.IsEmpty() || !Character->Combat->CanAct()) return false;
    const FName Id=Queue[0];
    if (!Character->Combat->StartMove(Id)) return false;
    Queue.RemoveAt(0);
    return true;
}

void UGenichiroBrainComponent::ChoosePattern()
{
    const TArray<FBattlePattern> Patterns=GetEligiblePatterns();
    float Total=0.f;
    for (const FBattlePattern& P:Patterns) Total+=P.Weight;
    if (Total<=0.f) { ThinkAt=GetWorld()->GetTimeSeconds()+.2; return; }
    float Roll=Random.FRandRange(0.f,Total);
    for (const FBattlePattern& P:Patterns)
    {
        Roll-=P.Weight;
        if (Roll<=0.f) { BeginPattern(P); return; }
    }
    BeginPattern(Patterns.Last());
}

void UGenichiroBrainComponent::OnPlayerHealing()
{
    if (!bEnabled || !Character || !Character->bBoss) return;
    const double Now=GetWorld()->GetTimeSeconds();
    if (Now-LastMedicineReaction<5. || Character->DistanceToOpponent()>850.f || !Character->IsFacing(Character->Opponent,95.f)) return;
    if (Character->Combat->State!=EBattleState::Free) return;
    MedicineReactionAt=Now+.32;
    LastMedicineReaction=Now;
}

void UGenichiroBrainComponent::OnClash(EBattleResult Result,bool bBossWasDefender)
{
    if (!bEnabled || !Character) return;
    const double Now=GetWorld()->GetTimeSeconds();
    if (bBossWasDefender)
    {
        if (Result==EBattleResult::Block)
        {
            ++ConsecutiveClashes;
            bDeflectNext=ConsecutiveClashes>=2 || Random.FRand()<.35f;
            bGuardNext=true;
            ThinkAt=Now+.18;
        }
        else if (Result==EBattleResult::Deflect)
        {
            Queue.Reset(); Queue.Add("Counter");
            CounterUntil=Now+.8;
            ThinkAt=Now+.17;
            bDeflectNext=false;
            ConsecutiveClashes=0;
        }
        else if (Result==EBattleResult::Hit)
        {
            Queue.Reset(); ActivePattern=NAME_None;
            ThinkAt=Now+.5;
            bGuardNext=true; bDeflectNext=Random.FRand()<.6f;
        }
    }
    else if (Result==EBattleResult::Deflect)
    {
        ++ConsecutiveClashes;
        if (ConsecutiveClashes>=3 && ActivePattern!=FName("LongCombo"))
        { Queue.Reset(); ThinkAt=Now+.65; ConsecutiveClashes=0; }
    }
    else if (Result==EBattleResult::Mikiri) { Queue.Reset(); ThinkAt=Now+1.3; }
}

void UGenichiroBrainComponent::TickComponent(float DeltaTime,ELevelTick TickType,FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime,TickType,ThisTickFunction);
    if (!bEnabled || !Character || !Character->bBoss || !Character->Opponent || !Character->CharacterData) return;
    ABattleGameMode* GM=GetWorld()->GetAuthGameMode<ABattleGameMode>();
    if (!GM || !GM->bRoundStarted || GM->bWon || GM->IsTransitioning()) return;
    if (Character->Opponent->Combat->State==EBattleState::Dead || Character->Opponent->Combat->State==EBattleState::Paired) return;
    UBattleCombatComponent* Combat=Character->Combat;
    if (!Combat->CanAct() || Character->HitPauseRemaining>0.f) return;
    const double Now=GetWorld()->GetTimeSeconds();
    if (MedicineReactionAt>0. && Now>=MedicineReactionAt)
    {
        MedicineReactionAt=-1.; Queue.Reset(); Queue.Add("MedicinePunish");
        if (ExecuteNext()) { ActivePattern="MedicinePunish"; return; }
    }
    if (!Queue.IsEmpty() && Now>=ThinkAt)
    {
        if (ExecuteNext()) return;
        Queue.Reset();
    }
    if (Combat->State==EBattleState::Attacking) return;
    const float Distance=Character->DistanceToOpponent();
    const FVector ToTarget=(Character->Opponent->GetActorLocation()-Character->GetActorLocation()).GetSafeNormal2D();
    Character->FaceOpponent(DeltaTime,8.f);
    Character->GetCharacterMovement()->MaxWalkSpeed=Character->CharacterData->WalkSpeed;
    if (Distance>300.f)
    {
        FVector Direction=ToTarget;
        if (!IsSpaceClear(Direction,120.f))
        {
            if (UNavigationPath* Path=UNavigationSystemV1::FindPathToLocationSynchronously(this,Character->GetActorLocation(),Character->Opponent->GetActorLocation()))
                if (Path->PathPoints.Num()>1) Direction=(Path->PathPoints[1]-Character->GetActorLocation()).GetSafeNormal2D();
        }
        if (IsSpaceClear(Direction,65.f)) Character->AddMovementInput(Direction);
    }
    else if (Distance<115.f && Combat->Posture>Combat->MaxPosture*.7f && IsSpaceClear(-ToTarget,100.f)) Character->AddMovementInput(-ToTarget,.5f);
    if (Now<ThinkAt || !Character->IsFacing(Character->Opponent,35.f)) return;
    ThinkAt=Now+Random.FRandRange(.28f,.6f);
    ChoosePattern();
}
