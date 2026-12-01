#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "BattleTypes.h"
#include "GenichiroScript.h"
#include "GenichiroBrainComponent.generated.h"

class ABattleCharacter;

UCLASS(ClassGroup=(Battle), meta=(BlueprintSpawnableComponent))
class SEKIROBATTLE_API UGenichiroBrainComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UGenichiroBrainComponent();
    virtual void BeginPlay() override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Seed = 710000;
    UPROPERTY(BlueprintReadOnly) FName ActivePattern;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bEnabled = true;
    UFUNCTION(BlueprintCallable) void ResetBrain();
    UFUNCTION(BlueprintCallable) void OnPlayerHealing();
    UFUNCTION(BlueprintCallable) void OnClash(EBattleResult Result, bool bBossWasDefender);
    UFUNCTION(BlueprintPure) bool WantsToGuard() const;
    UFUNCTION(BlueprintPure) bool WantsToDeflect() const;
    UFUNCTION(BlueprintPure) TArray<FBattlePattern> GetEligiblePatterns() const;
    bool IsSpaceClear(const FVector& Direction, float DistanceCm) const;
    void DiscardPlan();
    void OnScriptEvent(FName Kind, int32 EffectId = 0, bool bFromOpponent = false);
    void OnScriptClash();
    void OnScriptMoveFinished(int32 AttackSerial);
    int32 LastStartedAnimation() const { return LastAnimation; }

private:
    UPROPERTY(Transient) TObjectPtr<ABattleCharacter> Character;
    FGenichiroScript Script;
    int32 ScriptId = 0;
    bool bReady = false;
    bool bPumping = false;
    bool bReplan = false;
    int32 PlayingSerial = INDEX_NONE; // Includes native clash reactions, which have no Lua subgoal.
    int32 LastAnimation = 0;
    float LastMoveTime = 0.f;
    double GoalEnds = 0;
    TOptional<FGenichiroGoal> Running;
    TArray<FGenichiroGoal> Queue;

    bool CanThink() const;
    bool EnsureScript();
    FGenichiroInput Snapshot() const;
    void Evaluate(const FGenichiroInput& Input, bool bInterrupt);
    void PumpGoals(float DeltaTime);
    void CompleteGoal(bool bSucceeded);
    bool UpdateLocomotion(const FGenichiroGoal& Goal, float DeltaTime);
    float FreeDistance(const FVector& Direction, float DistanceCm) const;
};
