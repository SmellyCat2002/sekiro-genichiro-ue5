#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "BattleTypes.h"
#include "BattleGameMode.generated.h"
class ABattleCharacter;
class UBattleHUDWidget;
class UInputAction;
class UInputMappingContext;

UCLASS(Blueprintable)
class SEKIROBATTLE_API ABattleGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ABattleGameMode();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TSubclassOf<ABattleCharacter> BossClass;
    UPROPERTY(EditAnywhere, BlueprintReadOnly) TObjectPtr<UBattleCharacterData> TomoeData;
    UPROPERTY(BlueprintReadOnly) TObjectPtr<ABattleCharacter> Wolf;
    UPROPERTY(BlueprintReadOnly) TObjectPtr<ABattleCharacter> Boss;
    UPROPERTY(BlueprintReadOnly) int32 Phase = 0;
    UPROPERTY(BlueprintReadOnly) bool bWon = false;
    UPROPERTY(BlueprintReadOnly) bool bRoundStarted = false;
    UPROPERTY(BlueprintReadOnly) FText Announcement;
    UPROPERTY(BlueprintReadOnly) float AnnouncementTime = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FVector BossSpawn = FVector(400.f, 0.f, 100.f);
    UFUNCTION(BlueprintCallable) bool TryDeathblow();
    UFUNCTION(BlueprintCallable) bool TryMikiri(ABattleCharacter* Attacker);
    UFUNCTION(BlueprintCallable) void RestartBattle();
    UFUNCTION(BlueprintCallable) void SetAnnouncement(const FText& Text, float Seconds = 2.f);
    UFUNCTION(BlueprintCallable) void ClearProjectiles();
    UFUNCTION(BlueprintCallable) void EndForPlayerDeath();
    UFUNCTION(BlueprintPure) bool IsTransitioning() const { return PairRemaining > 0.f; }
private:
    float PairRemaining = 0.f;
    float IntroRemaining = 1.5f;
    bool bDeathblowPair = false;
    bool bMikiriPair = false;
    bool bModelSwitched = false;
    int32 PairPhase = 0;
    bool AlignPair(float Distance);
    void FinishPair();
    void AdvancePhase();
};

UCLASS(Blueprintable)
class SEKIROBATTLE_API ABattlePlayerController : public APlayerController
{
    GENERATED_BODY()
public:
    ABattlePlayerController();
    virtual void BeginPlay() override;
    virtual void SetupInputComponent() override;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TSubclassOf<UBattleHUDWidget> HUDClass;
    UPROPERTY(BlueprintReadOnly) TObjectPtr<UBattleHUDWidget> BattleHUD;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TObjectPtr<UInputAction> PauseAction;
    UFUNCTION(BlueprintCallable) void TogglePauseMenu();
    UFUNCTION(BlueprintCallable) void ResumeBattle();
    UFUNCTION(BlueprintCallable) void RestartBattle();
    UFUNCTION(BlueprintCallable) void ReviveWolf();
    UFUNCTION(BlueprintCallable) void ShowDeathMenu();
    UFUNCTION(BlueprintCallable) void ShowVictoryMenu();
private:
    bool bMenuOpen = false;
};
