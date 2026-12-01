#include "BattleProjectile.h"
#include "BattleCharacter.h"
#include "BattleCombatComponent.h"
#include "GenichiroBrainComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "Engine/StaticMesh.h"

ABattleProjectile::ABattleProjectile()
{
    PrimaryActorTick.bCanEverTick=false;
    Collision=CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
    Collision->InitSphereRadius(6.f);
    Collision->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    Collision->SetNotifyRigidBodyCollision(true);
    RootComponent=Collision;
    Visual=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Arrow"));
    Visual->SetupAttachment(RootComponent);
    Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Movement=CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Flight"));
    Movement->UpdatedComponent=Collision;
    Movement->InitialSpeed=2300.f;
    Movement->MaxSpeed=2300.f;
    Movement->ProjectileGravityScale=.05f;
    Movement->bRotationFollowsVelocity=true;
    Movement->bForceSubStepping=true;
    InitialLifeSpan=5.f;
}

void ABattleProjectile::BeginPlay()
{
    Super::BeginPlay();
    Collision->OnComponentHit.AddDynamic(this,&ABattleProjectile::OnHit);
    if (GetOwner()) Collision->IgnoreActorWhenMoving(GetOwner(),true);
}

void ABattleProjectile::Launch(ABattleCharacter* InShooter,const FVector& Direction,EBattleAttack Type,float InDamage,float InPosture)
{
    Shooter=InShooter; AttackType=Type; Damage=InDamage; PostureDamage=InPosture;
    Collision->IgnoreActorWhenMoving(InShooter,true);
    const float Speed=Type==EBattleAttack::Lightning?1750.f:2300.f;
    Movement->Velocity=Direction*Speed;
    Movement->MaxSpeed=Speed;
    if (Type==EBattleAttack::Lightning)
    {
        Collision->SetSphereRadius(24.f);
        Movement->ProjectileGravityScale=0.f;
        if (InShooter->CharacterData && InShooter->CharacterData->LightningEffect)
            UNiagaraFunctionLibrary::SpawnSystemAttached(InShooter->CharacterData->LightningEffect,Collision,NAME_None,FVector::ZeroVector,FRotator::ZeroRotator,EAttachLocation::SnapToTarget,true);
    }
    else
    {
        UStaticMesh* Mesh=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Sekiro/Genichiro/Weapons/Static/SM_c7100_Arrow.SM_c7100_Arrow"));
        if (Mesh)
        {
            Visual->SetStaticMesh(Mesh);
            const FBoxSphereBounds Bounds=Mesh->GetBounds();
            const FVector Size=Bounds.BoxExtent*2.f;
            FVector Axis=FVector::ForwardVector;
            if (Size.Y>=Size.X && Size.Y>=Size.Z) Axis=FVector::RightVector;
            else if (Size.Z>=Size.X && Size.Z>=Size.Y) Axis=FVector::UpVector;
            const FQuat Rot=FQuat::FindBetweenNormals(Axis,FVector::ForwardVector);
            const float Scale=75.f/FMath::Max(Size.GetMax(),1.f);
            Visual->SetRelativeRotation(Rot);
            Visual->SetRelativeScale3D(FVector(Scale));
            Visual->SetRelativeLocation(Rot.RotateVector(-Bounds.Origin*Scale));
        }
    }
}

void ABattleProjectile::OnHit(UPrimitiveComponent* HitComponent,AActor* OtherActor,UPrimitiveComponent* OtherComponent,FVector Impulse,const FHitResult& Hit)
{
    if (bResolved || !OtherActor || OtherActor==Shooter) return;
    bResolved=true;
    if (ABattleCharacter* Target=Cast<ABattleCharacter>(OtherActor))
        if (Shooter && Target->bBoss!=Shooter->bBoss)
        {
            if (Target->bBoss) Target->Brain->OnScriptEvent(TEXT("ShootImpact"));
            Target->Combat->ReceiveAttack(Shooter,AttackType,Damage,PostureDamage,Hit.ImpactPoint);
        }
    Destroy();
}
