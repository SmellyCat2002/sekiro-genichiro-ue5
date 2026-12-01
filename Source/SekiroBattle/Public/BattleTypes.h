#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "BattleTypes.generated.h"

class UAnimMontage;
class UAnimSequence;
class UAnimInstance;
class UBlendSpace;
class USoundBase;
class UNiagaraSystem;
class USkeletalMesh;
class UStaticMesh;

UENUM(BlueprintType)
enum class EBattleState : uint8 { Free, Attacking, Dodging, Healing, Staggered, DeathblowReady, Paired, Dead, Transition, Victory };
UENUM(BlueprintType)
enum class EBattleAttack : uint8 { Slash, Thrust, Sweep, Arrow, Lightning, Grab, GuardableGrab };
UENUM(BlueprintType)
enum class EBattleResult : uint8 { Miss, Hit, Block, Deflect, Mikiri, JumpAvoid, LightningCatch, Deathblow };

USTRUCT(BlueprintType)
struct FBattleWindow
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Start = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float End = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bOverrideAttack = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) EBattleAttack Attack = EBattleAttack::Slash;
};

USTRUCT(BlueprintType)
struct FBattleBladeSample
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Time = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FVector Base = FVector::ZeroVector;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FVector Tip = FVector::ZeroVector;
};

USTRUCT(BlueprintType)
struct FBattleCue
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Time = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TObjectPtr<USoundBase> Sound = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TObjectPtr<UNiagaraSystem> Effect = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName Socket = NAME_None;
};

USTRUCT(BlueprintType)
struct FBattleMove
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName Id;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FString Source;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TObjectPtr<UAnimMontage> Montage = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) EBattleState State = EBattleState::Attacking;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) EBattleAttack Attack = EBattleAttack::Slash;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FBattleWindow> Windows;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FBattleBladeSample> Blade;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FBattleCue> Cues;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<float> Projectiles;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<EBattleAttack> ProjectileTypes;
    // -1 keeps the existing move-type cue. Source moves without a peril marker use -2.
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float PerilAt = -1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Damage = 20.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Posture = 16.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float PlayRate = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Duration = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float CancelAt = 0.65f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float BufferAt = 0.4f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float TurnUntil = 0.25f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float EffectAt = -1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float InvulnerableStart = -1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float InvulnerableEnd = -1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bInterruptible = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bUsesRootMotion = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bJumpAttack = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float JumpAt = -1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName NextMove;
};

USTRUCT(BlueprintType)
struct FBattlePattern
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName Id;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FName> Moves;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float MinDistance = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float MaxDistance = 500.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Weight = 10.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Cooldown = 3.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 MinPhase = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 MaxPhase = 2;
};

UCLASS(BlueprintType)
class SEKIROBATTLE_API UBattleCharacterData : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FText DisplayName;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<USkeletalMesh> Mesh;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<class UPhysicsAsset> DeathPhysics;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TSubclassOf<UAnimInstance> AnimationClass;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UBlendSpace> Locomotion;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UAnimSequence> Guard;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TMap<FName, FBattleMove> Moves;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TArray<FBattlePattern> Patterns;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float MaxHealth = 100.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float MaxPosture = 100.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float PostureRecovery = 13.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float WalkSpeed = 380.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float SprintSpeed = 680.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float MeshZ = -92.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) float MeshYaw = -90.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FName BladeBase = "BladeBase";
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FName BladeTip = "BladeTip";
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMesh> Sword;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) FName SwordSocket = "KusabimaruGrip";
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<USoundBase> DeflectSound;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<USoundBase> HitSound;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<USoundBase> PerilousSound;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UNiagaraSystem> ClashEffect;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UNiagaraSystem> LightningEffect;
};

// A time-domain defense snapshot keeps adjudication deterministic and testable.
USTRUCT(BlueprintType)
struct FBattleDefense
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bCanReceive = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bFacing = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bGuarding = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bDeflecting = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bInvulnerable = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bAirborne = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bMikiri = false;
};

namespace BattleRules
{
    SEKIROBATTLE_API EBattleResult Resolve(EBattleAttack Attack, const FBattleDefense& Defense);
    SEKIROBATTLE_API bool CrossesWindow(float Previous, float Current, const FBattleWindow& Window);
    SEKIROBATTLE_API float DeflectWindow(int32 RecentPresses);
    SEKIROBATTLE_API float RecoveryRate(float HealthFraction, float BaseRate, bool bGuarding);
}
