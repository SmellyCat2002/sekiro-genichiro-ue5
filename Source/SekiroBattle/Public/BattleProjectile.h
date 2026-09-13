#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BattleTypes.h"
#include "BattleProjectile.generated.h"
class ABattleCharacter;
class USphereComponent;
class UStaticMeshComponent;
class UProjectileMovementComponent;
class UNiagaraComponent;

UCLASS()
class SEKIROBATTLE_API ABattleProjectile : public AActor
{
    GENERATED_BODY()
public:
    ABattleProjectile();
    virtual void BeginPlay() override;
    UPROPERTY(VisibleAnywhere) TObjectPtr<USphereComponent> Collision;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Visual;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UProjectileMovementComponent> Movement;
    UPROPERTY(BlueprintReadOnly) TObjectPtr<ABattleCharacter> Shooter;
    UPROPERTY(BlueprintReadOnly) EBattleAttack AttackType = EBattleAttack::Arrow;
    UPROPERTY(BlueprintReadOnly) float Damage = 20.f;
    UPROPERTY(BlueprintReadOnly) float PostureDamage = 20.f;
    void Launch(ABattleCharacter* InShooter, const FVector& Direction, EBattleAttack Type, float InDamage, float InPosture);
private:
    bool bResolved = false;
    UFUNCTION() void OnHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComponent, FVector Impulse, const FHitResult& Hit);
};
