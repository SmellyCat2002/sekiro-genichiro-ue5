#include "BattleCharacter.h"
#include "BattleCombatComponent.h"
#include "GenichiroBrainComponent.h"
#include "BattleGameMode.h"
#include "UObject/UObjectGlobals.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraComponent.h"
#include "Engine/LocalPlayer.h"

void UBattleAnimInstance::NativeInitializeAnimation()
{
    Super::NativeInitializeAnimation();
    SetRootMotionMode(ERootMotionMode::RootMotionFromMontagesOnly);
}

void UBattleAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
    Super::NativeUpdateAnimation(DeltaSeconds);
    if (const ABattleCharacter* C=Cast<ABattleCharacter>(TryGetPawnOwner()))
    {
        const FVector Local=C->GetActorRotation().UnrotateVector(C->GetVelocity());
        ForwardSpeed=FMath::FInterpTo(ForwardSpeed,Local.X,DeltaSeconds,12.f);
        RightSpeed=FMath::FInterpTo(RightSpeed,Local.Y,DeltaSeconds,12.f);
        Speed=C->GetVelocity().Size2D();
        bGuarding=C->Combat->IsGuarding();
        GuardAlpha=FMath::FInterpTo(GuardAlpha,bGuarding?1.f:0.f,DeltaSeconds,24.f);
        bAirborne=C->GetCharacterMovement()->IsFalling();
    }
}

ABattleCharacter::ABattleCharacter()
{
    PrimaryActorTick.bCanEverTick=true;
    GetCapsuleComponent()->InitCapsuleSize(31.f,92.f);
    GetCapsuleComponent()->SetCollisionProfileName(TEXT("Pawn"));
    GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    GetMesh()->SetRelativeLocation(FVector(0,0,-92.f));
    GetMesh()->SetRelativeRotation(FRotator(0,-90.f,0));
    GetMesh()->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    GetMesh()->bEnableUpdateRateOptimizations=false;
    GetCharacterMovement()->bOrientRotationToMovement=true;
    GetCharacterMovement()->RotationRate=FRotator(0,650.f,0);
    GetCharacterMovement()->MaxWalkSpeed=380.f;
    GetCharacterMovement()->MaxAcceleration=2300.f;
    GetCharacterMovement()->BrakingDecelerationWalking=2600.f;
    GetCharacterMovement()->GroundFriction=9.f;
    GetCharacterMovement()->JumpZVelocity=590.f;
    GetCharacterMovement()->GravityScale=1.9f;
    GetCharacterMovement()->AirControl=.55f;
    GetCharacterMovement()->bUseRVOAvoidance=false;
    GetCharacterMovement()->NavAgentProps.bCanJump=true;
    bUseControllerRotationYaw=false;
    Combat=CreateDefaultSubobject<UBattleCombatComponent>(TEXT("Combat"));
    Brain=CreateDefaultSubobject<UGenichiroBrainComponent>(TEXT("GenichiroBrain"));
    CameraBoom=CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
    CameraBoom->SetupAttachment(RootComponent);
    CameraBoom->SetRelativeLocation(FVector(0,0,48.f));
    CameraBoom->TargetArmLength=430.f;
    CameraBoom->SocketOffset=FVector(0,45.f,25.f);
    CameraBoom->bUsePawnControlRotation=true;
    CameraBoom->bEnableCameraLag=true;
    CameraBoom->CameraLagSpeed=12.f;
    CameraBoom->ProbeSize=18.f;
    FollowCamera=CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
    FollowCamera->SetupAttachment(CameraBoom,USpringArmComponent::SocketName);
    FollowCamera->bUsePawnControlRotation=false;
    FollowCamera->FieldOfView=76.f;
    Sword=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Kusabimaru"));
    Sword->SetupAttachment(GetMesh(),TEXT("KusabimaruGrip"));
    Sword->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Sword->SetGenerateOverlapEvents(false);
    AutoPossessAI=EAutoPossessAI::PlacedInWorldOrSpawned;
}

void ABattleCharacter::BeginPlay()
{
    Super::BeginPlay();
    if (CharacterData) ApplyCharacterData(CharacterData);
    Brain->bEnabled=bBoss;
    if (!bBoss)
    {
        if (APlayerController* PC=Cast<APlayerController>(GetController()))
        {
            if (ULocalPlayer* LP=PC->GetLocalPlayer())
                if (UEnhancedInputLocalPlayerSubsystem* Subsystem=LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
                    if (InputMapping) Subsystem->AddMappingContext(InputMapping,0);
            PC->SetControlRotation(FRotator(-12.f,GetActorRotation().Yaw,0));
        }
    }
}

void ABattleCharacter::ApplyCharacterData(UBattleCharacterData* Data,bool bResetResources)
{
    if (!Data || !Data->Mesh) return;
    if ((bBoss || !Data->Patterns.IsEmpty()) && Data->GetOuter() != this)
    {
        if (SourceBossData == Data && CharacterData && CharacterData->GetOuter() == this)
            Data = CharacterData.Get();
        else
        {
            SourceBossData = Data;
            Data = DuplicateObject<UBattleCharacterData>(Data, this, MakeUniqueObjectName(this, Data->GetClass(), Data->GetFName()));
            Data->SetFlags(RF_Transient);
        }
    }
    CharacterData=Data;
    GetMesh()->SetSkeletalMesh(Data->Mesh);
    GetMesh()->SetRelativeLocation(FVector(0,0,Data->MeshZ));
    GetMesh()->SetRelativeRotation(FRotator(0,Data->MeshYaw,0));
    GetMesh()->SetRelativeScale3D(FVector::OneVector);
    GetMesh()->SetAnimationMode(EAnimationMode::AnimationBlueprint);
    if (Data->AnimationClass) GetMesh()->SetAnimInstanceClass(Data->AnimationClass);
    Sword->SetStaticMesh(Data->Sword);
    Sword->SetVisibility(Data->Sword!=nullptr);
    if (Data->Sword) Sword->AttachToComponent(GetMesh(),FAttachmentTransformRules::SnapToTargetIncludingScale,Data->SwordSocket);
    GetCharacterMovement()->MaxWalkSpeed=Data->WalkSpeed;
    Combat->Initialize(Data,bResetResources);
}

void ABattleCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
    Super::SetupPlayerInputComponent(PlayerInputComponent);
    UEnhancedInputComponent* Input=CastChecked<UEnhancedInputComponent>(PlayerInputComponent);
    if (MoveAction)
    {
        Input->BindAction(MoveAction,ETriggerEvent::Triggered,this,&ABattleCharacter::MoveInput);
        Input->BindAction(MoveAction,ETriggerEvent::Completed,this,&ABattleCharacter::ClearMoveInput);
        Input->BindAction(MoveAction,ETriggerEvent::Canceled,this,&ABattleCharacter::ClearMoveInput);
    }
    if (LookAction) Input->BindAction(LookAction,ETriggerEvent::Triggered,this,&ABattleCharacter::LookInput);
    if (AttackAction)
    {
        Input->BindAction(AttackAction,ETriggerEvent::Started,this,&ABattleCharacter::AttackPressed);
        Input->BindAction(AttackAction,ETriggerEvent::Completed,this,&ABattleCharacter::AttackReleased);
        Input->BindAction(AttackAction,ETriggerEvent::Canceled,this,&ABattleCharacter::AttackReleased);
    }
    if (GuardAction)
    {
        Input->BindAction(GuardAction,ETriggerEvent::Started,this,&ABattleCharacter::GuardPressed);
        Input->BindAction(GuardAction,ETriggerEvent::Completed,this,&ABattleCharacter::GuardReleased);
        Input->BindAction(GuardAction,ETriggerEvent::Canceled,this,&ABattleCharacter::GuardReleased);
    }
    if (DodgeAction)
    {
        Input->BindAction(DodgeAction,ETriggerEvent::Started,this,&ABattleCharacter::DodgePressed);
        Input->BindAction(DodgeAction,ETriggerEvent::Completed,this,&ABattleCharacter::DodgeReleased);
        Input->BindAction(DodgeAction,ETriggerEvent::Canceled,this,&ABattleCharacter::DodgeReleased);
    }
    if (JumpAction) Input->BindAction(JumpAction,ETriggerEvent::Started,this,&ABattleCharacter::JumpPressed);
    if (HealAction) Input->BindAction(HealAction,ETriggerEvent::Started,this,&ABattleCharacter::HealPressed);
    if (LockAction) Input->BindAction(LockAction,ETriggerEvent::Started,this,&ABattleCharacter::ToggleLock);
}

void ABattleCharacter::MoveInput(const FInputActionValue& Value) { MoveAxes=Value.Get<FVector2D>(); }
void ABattleCharacter::ClearMoveInput(const FInputActionValue& Value) { MoveAxes=FVector2D::ZeroVector; }
void ABattleCharacter::LookInput(const FInputActionValue& Value)
{
    if (bLockedOn || Combat->State==EBattleState::Paired || Combat->State==EBattleState::Transition) return;
    const FVector2D Axis=Value.Get<FVector2D>();
    AddControllerYawInput(Axis.X*.8f); AddControllerPitchInput(Axis.Y*.65f);
}

FVector ABattleCharacter::GetMoveDirection() const
{
    if (!Controller || MoveAxes.IsNearlyZero()) return FVector::ZeroVector;
    const FRotator Yaw(0,Controller->GetControlRotation().Yaw,0);
    return (Yaw.Vector()*MoveAxes.Y+FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y)*MoveAxes.X).GetSafeNormal2D();
}

void ABattleCharacter::ToggleLock()
{
    if (Opponent && Opponent->Combat->State!=EBattleState::Dead && Opponent->Combat->State!=EBattleState::Victory)
        bLockedOn=!bLockedOn;
}

void ABattleCharacter::AttackPressed()
{
    bAttackHeld=true; AttackPressedTime=GetWorld()->GetTimeSeconds(); bChargeUpgraded=false;
    if (Combat->bHasLightning && Combat->TryLightningReturn()) return;
    if (ABattleGameMode* GM=GetWorld()->GetAuthGameMode<ABattleGameMode>()) if (GM->TryDeathblow()) return;
    if (Combat->CanAct() && !bBoss && Opponent && DistanceToOpponent()<350.f) FaceOpponent(.2f,20.f);
    Combat->BufferAttack();
}
void ABattleCharacter::AttackReleased() { bAttackHeld=false; }
void ABattleCharacter::GuardPressed() { Combat->SetGuard(true); }
void ABattleCharacter::GuardReleased() { Combat->SetGuard(false); }
void ABattleCharacter::DodgePressed()
{
    bSprintHeld=true; SprintPressedTime=GetWorld()->GetTimeSeconds();
    FVector Direction=GetMoveDirection();
    if (Direction.IsNearlyZero()) Direction=GetActorForwardVector();
    Combat->TryDodge(Direction);
}
void ABattleCharacter::DodgeReleased() { bSprintHeld=false; }
void ABattleCharacter::HealPressed() { Combat->TryHeal(); }

void ABattleCharacter::JumpPressed()
{
    if (Combat->State==EBattleState::Dead || Combat->State==EBattleState::Paired || Combat->State==EBattleState::Transition) return;
    if (GetCharacterMovement()->IsFalling())
    {
        if (!bAirStompUsed && Opponent && DistanceToOpponent()<165.f && IsElevated() && IsFacing(Opponent,95.f))
        {
            bAirStompUsed=true;
            LaunchCharacter(FVector(0,0,500.f),false,true);
            Opponent->Combat->AddPosture(28.f,true);
            PlayFeedback(EBattleResult::Mikiri,Opponent->GetActorLocation()+FVector(0,0,65));
        }
        return;
    }
    if (!Combat->CanAct()) return;
    Combat->StopMove(.08f);
    Combat->SetState(EBattleState::Free);
    Jump();
    Combat->StartMove("Jump",true);
}

void ABattleCharacter::Landed(const FHitResult& Hit)
{
    Super::Landed(Hit);
    bAirStompUsed=false;
    Combat->OnLanded();
}

float ABattleCharacter::DistanceToOpponent() const { return Opponent?FVector::Dist2D(GetActorLocation(),Opponent->GetActorLocation()):99999.f; }
bool ABattleCharacter::IsFacing(const ABattleCharacter* Target,float HalfAngle) const
{
    if (!Target) return true;
    return FVector::DotProduct(GetActorForwardVector(),(Target->GetActorLocation()-GetActorLocation()).GetSafeNormal2D())>=FMath::Cos(FMath::DegreesToRadians(HalfAngle));
}
bool ABattleCharacter::IsElevated() const
{
    if (!GetCharacterMovement()->IsFalling()) return false;
    FHitResult Hit; FCollisionQueryParams Params(SCENE_QUERY_STAT(BattleAirHeight),false,this);
    if (Opponent) Params.AddIgnoredActor(Opponent);
    const FVector Feet=GetActorLocation()-FVector(0,0,GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
    const bool bGround=GetWorld()->LineTraceSingleByChannel(Hit,Feet+FVector(0,0,10),Feet-FVector(0,0,45),ECC_Visibility,Params);
    return !bGround || Hit.Distance>45.f;
}

void ABattleCharacter::FaceOpponent(float DeltaSeconds,float TurnRate)
{
    if (!Opponent) return;
    FVector Direction=Opponent->GetActorLocation()-GetActorLocation(); Direction.Z=0.f;
    if (Direction.IsNearlyZero()) return;
    SetActorRotation(FMath::RInterpTo(GetActorRotation(),Direction.Rotation(),DeltaSeconds,TurnRate));
}

void ABattleCharacter::UpdateMovement(float DeltaSeconds)
{
    if (!CharacterData) return;
    const bool bLocked=bBoss || bLockedOn;
    GetCharacterMovement()->bOrientRotationToMovement=!bLocked && Combat->State==EBattleState::Free;
    if (bLocked && Combat->State==EBattleState::Free) FaceOpponent(DeltaSeconds,10.f);
    else if (Combat->State==EBattleState::Attacking)
    {
        const FBattleMove* M=Combat->GetActiveMove();
        if (M && Combat->MoveTime<M->TurnUntil && (bLocked || DistanceToOpponent()<300.f)) FaceOpponent(DeltaSeconds,6.f);
    }
    if (bBoss || HitPauseRemaining>0.f) return;
    const bool bSprint=bSprintHeld && GetWorld()->GetTimeSeconds()-SprintPressedTime>.28 && !Combat->IsGuarding();
    GetCharacterMovement()->MaxWalkSpeed=(bSprint?CharacterData->SprintSpeed:CharacterData->WalkSpeed)*(Combat->IsGuarding()?.48f:1.f);
    if (Combat->State==EBattleState::Free) AddMovementInput(GetMoveDirection(),FMath::Min(MoveAxes.Size(),1.f));
    if (bAttackHeld && !bChargeUpgraded && Combat->ActiveMoveId==FName("Slash1") && GetWorld()->GetTimeSeconds()-AttackPressedTime>=.26)
    {
        const FBattleMove* M=Combat->GetActiveMove();
        if (M && !M->Windows.IsEmpty() && Combat->MoveTime<M->Windows[0].Start)
        { bChargeUpgraded=true; Combat->StartMove("Thrust",true); }
    }
}

void ABattleCharacter::UpdateCamera(float DeltaSeconds)
{
    if (bBoss || !Controller) return;
    if (bLockedOn && Opponent)
    {
        if (Opponent->Combat->State==EBattleState::Dead || Opponent->Combat->State==EBattleState::Victory) bLockedOn=false;
        else
        {
            const FVector Aim=FMath::Lerp(GetActorLocation(),Opponent->GetActorLocation(),.66f)+FVector(0,0,32.f);
            FRotator Desired=(Aim-FollowCamera->GetComponentLocation()).Rotation();
            Desired.Pitch=FMath::Clamp(Desired.Pitch,-28.f,15.f); Desired.Roll=0.f;
            Controller->SetControlRotation(FMath::RInterpTo(Controller->GetControlRotation(),Desired,DeltaSeconds,7.f));
        }
    }
    if (!bLockedOn)
    {
        FRotator R=Controller->GetControlRotation(); R.Pitch=FMath::Clamp(FRotator::NormalizeAxis(R.Pitch),-65.f,35.f); R.Roll=0.f; Controller->SetControlRotation(R);
    }
    FeedbackPulse=FMath::FInterpTo(FeedbackPulse,0.f,DeltaSeconds,18.f);
    FollowCamera->SetFieldOfView(FMath::FInterpTo(FollowCamera->FieldOfView,76.f+FeedbackPulse*1.2f,DeltaSeconds,18.f));
    const float DesiredArm=Combat->State==EBattleState::Paired?330.f:(bLockedOn?FMath::Clamp(380.f+DistanceToOpponent()*.1f,400.f,500.f):430.f);
    CameraBoom->TargetArmLength=FMath::FInterpTo(CameraBoom->TargetArmLength,DesiredArm,DeltaSeconds,3.f);
}

void ABattleCharacter::ApplyHitPause(float Seconds)
{
    HitPauseRemaining=FMath::Max(HitPauseRemaining,Seconds);
    GetMesh()->bPauseAnims=true;
    GetCharacterMovement()->StopMovementImmediately();
}

void ABattleCharacter::PlayFeedback(EBattleResult Result,FVector Location)
{
    if (!CharacterData) return;
    const bool bMetal=Result==EBattleResult::Block || Result==EBattleResult::Deflect || Result==EBattleResult::Mikiri;
    USoundBase* Sound=bMetal?CharacterData->DeflectSound.Get():CharacterData->HitSound.Get();
    if (Sound) UGameplayStatics::PlaySoundAtLocation(this,Sound,Location,Result==EBattleResult::Deflect?.85f:.55f,1.f);
    UNiagaraSystem* Effect=(Result==EBattleResult::LightningCatch)?CharacterData->LightningEffect.Get():CharacterData->ClashEffect.Get();
    if (Effect && (bMetal || Result==EBattleResult::LightningCatch))
        UNiagaraFunctionLibrary::SpawnSystemAtLocation(this,Effect,Location,FRotator::ZeroRotator,FVector(Result==EBattleResult::Deflect?.8f:.4f),true,true,ENCPoolMethod::AutoRelease);
    FeedbackPulse=Result==EBattleResult::Deflect?1.f:.45f;
    if (Opponent && !Opponent->bBoss) Opponent->FeedbackPulse=FeedbackPulse;
}

void ABattleCharacter::ReleaseControls()
{
    MoveAxes=FVector2D::ZeroVector;
    bSprintHeld=bAttackHeld=false;
    Combat->SetGuard(false);
    ConsumeMovementInputVector();
}

void ABattleCharacter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (HitPauseRemaining>0.f)
    {
        HitPauseRemaining=FMath::Max(0.f,HitPauseRemaining-DeltaSeconds);
        if (HitPauseRemaining<=0.f) GetMesh()->bPauseAnims=false;
    }
    UpdateMovement(DeltaSeconds);
    UpdateCamera(DeltaSeconds);
}
