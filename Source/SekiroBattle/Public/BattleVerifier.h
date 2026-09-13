#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BattleTypes.h"
#include "BattleVerifier.generated.h"
class ABattleGameMode;
class ABattleCharacter;
class ABattlePlayerController;

// Explicit command-line test fixture; never spawned during ordinary Play.
UCLASS()
class SEKIROBATTLE_API ABattleVerifier : public AActor
{
    GENERATED_BODY()
public:
    ABattleVerifier();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
private:
    UPROPERTY() TObjectPtr<ABattleGameMode> GM;
    UPROPERTY() TObjectPtr<ABattleCharacter> Wolf;
    UPROPERTY() TObjectPtr<ABattleCharacter> Boss;
    UPROPERTY() TObjectPtr<ABattlePlayerController> PC;
    UFUNCTION() void OnCombat(ABattleCharacter* Attacker,ABattleCharacter* Defender,EBattleResult Result,FVector Location);
    FString Mode;
    int32 FPS=60,Stage=0,Failures=0,HitCount=0,Frame=0;
    float Age=0.f,TotalAge=0.f,NextAttack=0.f,NextGuard=0.f,NextJump=0.f;
    float MaxMeshOffset=0.f,MaxRootDistance=0.f;
    int32 LastPhase=0,Deathblows=0,Deflects=0,Mikiris=0,LightningReturns=0;
    bool bDone=false,bGuardKey=false,bMoveKey=false;
    TArray<FString> Checks;
    TArray<FString> Events;
    TMap<FKey,float> Releases;
    FVector StageOrigin;
    void Check(bool bPass,const FString& Name);
    void NextStage();
    void Fixture(float Distance=125.f);
    void Contracts(float DeltaSeconds);
    void Duel(float DeltaSeconds);
    void AIScenarios();
    void Key(FKey Key,bool Down);
    void Tap(FKey Key);
    void Finish();
};
