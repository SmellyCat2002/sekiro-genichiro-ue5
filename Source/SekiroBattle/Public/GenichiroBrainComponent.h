#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "BattleTypes.h"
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
    UPROPERTY(BlueprintReadOnly) int32 ConsecutiveClashes = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bEnabled = true;
    UFUNCTION(BlueprintCallable) void ResetBrain();
    UFUNCTION(BlueprintCallable) void OnPlayerHealing();
    UFUNCTION(BlueprintCallable) void OnClash(EBattleResult Result, bool bBossWasDefender);
    UFUNCTION(BlueprintPure) bool WantsToGuard() const;
    UFUNCTION(BlueprintPure) bool WantsToDeflect() const;
    UFUNCTION(BlueprintPure) TArray<FBattlePattern> GetEligiblePatterns() const;
    bool IsSpaceClear(const FVector& Direction, float Distance) const;
private:
    UPROPERTY(Transient) TObjectPtr<ABattleCharacter> Character;
    FRandomStream Random;
    TMap<FName, double> LastPatternTime;
    TArray<FName> Queue;
    double ThinkAt = 0.;
    double CounterUntil = 0.;
    double MedicineReactionAt = -1.;
    double LastMedicineReaction = -100.;
    bool bDeflectNext = false;
    bool bGuardNext = true;
    void ChoosePattern();
    void BeginPattern(const FBattlePattern& Pattern);
    bool ExecuteNext();
};
