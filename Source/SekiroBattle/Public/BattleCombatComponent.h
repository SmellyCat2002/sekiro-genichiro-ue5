#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "BattleTypes.h"
#include "BattleCombatComponent.generated.h"

class ABattleCharacter;
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FBattleCombatEvent, ABattleCharacter*, Attacker, ABattleCharacter*, Defender, EBattleResult, Result, FVector, Location);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FBattleVitalsChanged, float, Health, float, Posture);

UCLASS(ClassGroup=(Battle), meta=(BlueprintSpawnableComponent))
class SEKIROBATTLE_API UBattleCombatComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UBattleCombatComponent();
    virtual void BeginPlay() override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
    UPROPERTY(BlueprintReadOnly) EBattleState State = EBattleState::Free;
    UPROPERTY(BlueprintReadOnly) float Health = 100.f;
    UPROPERTY(BlueprintReadOnly) float Posture = 0.f;
    UPROPERTY(BlueprintReadOnly) float MaxHealth = 100.f;
    UPROPERTY(BlueprintReadOnly) float MaxPosture = 100.f;
    UPROPERTY(BlueprintReadOnly) bool bGuardHeld = false;
    UPROPERTY(BlueprintReadOnly) bool bHasLightning = false;
    UPROPERTY(BlueprintReadOnly) int32 Gourds = 5;
    UPROPERTY(BlueprintReadOnly) int32 Revives = 1;
    UPROPERTY(BlueprintReadOnly) FName ActiveMoveId;
    UPROPERTY(BlueprintReadOnly) float MoveTime = 0.f;
    UPROPERTY(BlueprintReadOnly) int32 AttackSerial = 0;
    UPROPERTY(BlueprintAssignable) FBattleCombatEvent OnCombatEvent;
    UPROPERTY(BlueprintAssignable) FBattleVitalsChanged OnVitalsChanged;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tuning") float InputBufferSeconds = 0.18f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tuning") float DeathblowSeconds = 4.f;

    UFUNCTION(BlueprintCallable) void Initialize(UBattleCharacterData* InData, bool bResetResources = true);
    UFUNCTION(BlueprintCallable) bool StartMove(FName MoveId, bool bForce = false);
    UFUNCTION(BlueprintCallable) void StopMove(float BlendOut = 0.1f);
    UFUNCTION(BlueprintCallable) void SetGuard(bool bPressed);
    UFUNCTION(BlueprintCallable) void BufferAttack();
    UFUNCTION(BlueprintCallable) bool TryDodge(const FVector& Direction);
    UFUNCTION(BlueprintCallable) bool TryHeal();
    UFUNCTION(BlueprintCallable) bool TryRevive();
    UFUNCTION(BlueprintCallable) bool TryLightningReturn();
    UFUNCTION(BlueprintCallable) EBattleResult ReceiveAttack(ABattleCharacter* Attacker, EBattleAttack Attack, float Damage, float PostureDamage, FVector Location);
    UFUNCTION(BlueprintCallable) void AddPosture(float Amount, bool bMayBreak = true);
    UFUNCTION(BlueprintCallable) void SetState(EBattleState NewState, float Duration = 0.f);
    UFUNCTION(BlueprintPure) bool CanAct() const;
    UFUNCTION(BlueprintPure) bool CanMove() const;
    UFUNCTION(BlueprintPure) bool IsDeflecting() const;
    UFUNCTION(BlueprintPure) bool IsGuarding() const;
    UFUNCTION(BlueprintPure) float GetMoveProgress() const;
    UFUNCTION(BlueprintPure) bool IsInvulnerable() const;
    const FBattleMove* GetActiveMove() const;
    FBattleDefense GetDefense(const ABattleCharacter* Attacker) const;
    void ForceDeath();
    void OnLanded();
    void EnterDeathblowReady();
    void Stagger(float Seconds, FName Animation = "Hit");
    void EmitResult(ABattleCharacter* Attacker, EBattleResult Result, const FVector& Location);
    bool HasHitTarget(int32 Window, const AActor* Target) const;
    int32 GetCompletedAttackCount() const { return CompletedAttacks; }
    double GetLastImpactTime() const { return LastImpactTime; }
    bool IsForwardDodge() const { return bForwardDodge; }
    void CollectScriptEffects(TSet<int32>& Out) const;
    bool IsScriptGuarding() const;
    bool IsScriptDeflecting() const;
    bool CancelScriptMove();

private:
    UPROPERTY(Transient) TObjectPtr<ABattleCharacter> Character;
    UPROPERTY(Transient) TObjectPtr<UBattleCharacterData> Data;
    TMap<int32, TSet<TWeakObjectPtr<AActor>>> HitTargets;
    TSet<int32> FiredProjectiles;
    TSet<int32> PlayedCues;
    TArray<double> GuardPresses;
    FTransform PreviousMeshTransform;
    float GuardWindow = .22f;
    double GuardStarted = -100.;
    double LastImpactTime = -100.;
    double StateEnds = -1.;
    double BufferedUntil = -1.;
    double LastAttackEnded = -100.;
    double LightningExpires = -1.;
    double ReviveInvulnerableUntil = -1.;
    float PreviousMoveTime = 0.f;
    int32 ComboIndex = 0;
    int32 CompletedAttacks = 0;
    bool bEffectApplied = false;
    bool bJumpApplied = false;
    bool bForwardDodge = false;
    int64 ScriptTimelineKey = -1;
    int64 AdditiveTimelineKey = -1;
    float AdditiveTime = 0.f;
    TSet<int32> ScriptWindowEffects;
    bool bScriptGuardWindow = false;
    FVector DodgeDirection = FVector::ForwardVector;
    void UpdateMove(float DeltaTime);
    void TraceWindow(int32 WindowIndex, float From, float To, const FBattleMove& Move);
    void FireProjectile(const FBattleMove& Move, int32 ProjectileIndex);
    void PlayPerilCue();
    void FinishMove();
    void UpdatePosture(float DeltaTime);
    void StartScriptTimeline(const FBattleMove& Move);
    void AdvanceScriptTimeline(float From, float To);
    void StopScriptTimeline();
    void SampleScriptEffects(float Time, float OverlayTime);
    void SendScriptEvent(FName Kind, int32 EffectId = 0);
    void ResolveScriptClash(UBattleCombatComponent& Defender, EBattleResult Result, int64 AttackKey, float HitTime);
};
