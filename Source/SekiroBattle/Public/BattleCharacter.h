#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Animation/AnimInstance.h"
#include "BattleTypes.h"
#include "BattleCharacter.generated.h"

class UBattleCombatComponent;
class UGenichiroBrainComponent;
class USpringArmComponent;
class UCameraComponent;
class UStaticMeshComponent;
class UInputMappingContext;
class UInputAction;
struct FInputActionValue;
class UNiagaraComponent;

UCLASS()
class SEKIROBATTLE_API UBattleAnimInstance : public UAnimInstance
{
    GENERATED_BODY()
public:
    virtual void NativeInitializeAnimation() override;
    virtual void NativeUpdateAnimation(float DeltaSeconds) override;
    UPROPERTY(BlueprintReadOnly, Category="Locomotion") float ForwardSpeed = 0.f;
    UPROPERTY(BlueprintReadOnly, Category="Locomotion") float RightSpeed = 0.f;
    UPROPERTY(BlueprintReadOnly, Category="Locomotion") float Speed = 0.f;
    UPROPERTY(BlueprintReadOnly, Category="Locomotion") bool bGuarding = false;
    UPROPERTY(BlueprintReadOnly, Category="Locomotion") float GuardAlpha = 0.f;
    UPROPERTY(BlueprintReadOnly, Category="Locomotion") bool bAirborne = false;
};

UCLASS(Blueprintable)
class SEKIROBATTLE_API ABattleCharacter : public ACharacter
{
    GENERATED_BODY()
public:
    ABattleCharacter();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
    virtual void Landed(const FHitResult& Hit) override;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UBattleCombatComponent> Combat;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UGenichiroBrainComponent> Brain;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<USpringArmComponent> CameraBoom;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UCameraComponent> FollowCamera;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> Sword;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Battle") TObjectPtr<UBattleCharacterData> CharacterData;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Battle") bool bBoss = false;
    UPROPERTY(BlueprintReadOnly) bool bLockedOn = false;
    UPROPERTY(BlueprintReadOnly) TObjectPtr<ABattleCharacter> Opponent;
    UPROPERTY(BlueprintReadOnly) int32 Phase = 0;
    UPROPERTY(BlueprintReadOnly) bool bSprintHeld = false;
    UPROPERTY(BlueprintReadOnly) bool bAttackHeld = false;
    UPROPERTY(BlueprintReadOnly) float HitPauseRemaining = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Input") TObjectPtr<UInputMappingContext> InputMapping;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Input") TObjectPtr<UInputAction> MoveAction;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Input") TObjectPtr<UInputAction> LookAction;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Input") TObjectPtr<UInputAction> AttackAction;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Input") TObjectPtr<UInputAction> GuardAction;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Input") TObjectPtr<UInputAction> DodgeAction;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Input") TObjectPtr<UInputAction> JumpAction;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Input") TObjectPtr<UInputAction> HealAction;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Input") TObjectPtr<UInputAction> LockAction;

    UFUNCTION(BlueprintCallable) void ApplyCharacterData(UBattleCharacterData* Data, bool bResetResources = true);
    UFUNCTION(BlueprintCallable) void FaceOpponent(float DeltaSeconds, float TurnRate = 12.f);
    UFUNCTION(BlueprintCallable) void ToggleLock();
    UFUNCTION(BlueprintCallable) void AttackPressed();
    UFUNCTION(BlueprintCallable) void AttackReleased();
    UFUNCTION(BlueprintCallable) void GuardPressed();
    UFUNCTION(BlueprintCallable) void GuardReleased();
    UFUNCTION(BlueprintCallable) void DodgePressed();
    UFUNCTION(BlueprintCallable) void DodgeReleased();
    UFUNCTION(BlueprintCallable) void JumpPressed();
    UFUNCTION(BlueprintCallable) void HealPressed();
    UFUNCTION(BlueprintCallable) void ApplyHitPause(float Seconds);
    UFUNCTION(BlueprintCallable) void PlayFeedback(EBattleResult Result, FVector Location);
    UFUNCTION(BlueprintCallable) void ReleaseControls();
    UFUNCTION(BlueprintPure) float DistanceToOpponent() const;
    UFUNCTION(BlueprintPure) bool IsFacing(const ABattleCharacter* Target, float HalfAngle = 75.f) const;
    UFUNCTION(BlueprintPure) bool IsElevated() const;
    FVector GetMoveDirection() const;
    void MoveInput(const FInputActionValue& Value);
    void LookInput(const FInputActionValue& Value);
    void ClearMoveInput(const FInputActionValue& Value);

private:
    UPROPERTY(Transient) TObjectPtr<UBattleCharacterData> SourceBossData;
    FVector2D MoveAxes = FVector2D::ZeroVector;
    double AttackPressedTime = -1.;
    double SprintPressedTime = -1.;
    bool bChargeUpgraded = false;
    bool bAirStompUsed = false;
    float FeedbackPulse = 0.f;
    void UpdateCamera(float DeltaSeconds);
    void UpdateMovement(float DeltaSeconds);
};
