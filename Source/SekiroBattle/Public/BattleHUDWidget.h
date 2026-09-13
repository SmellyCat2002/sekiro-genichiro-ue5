#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "BattleHUDWidget.generated.h"
class UProgressBar;
class UTextBlock;
class UCanvasPanel;
class UVerticalBox;
class UButton;
class UBorder;

UCLASS(Blueprintable)
class SEKIROBATTLE_API UBattleHUDWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    virtual void NativeOnInitialized() override;
    virtual void NativeTick(const FGeometry& MyGeometry, float DeltaSeconds) override;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Style") FLinearColor HealthColor = FLinearColor(.62f,.055f,.035f,1.f);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Style") FLinearColor PostureColor = FLinearColor(.95f,.56f,.15f,1.f);
    UFUNCTION(BlueprintCallable) void ShowMenu(int32 Mode);
    UFUNCTION(BlueprintCallable) void HideMenu();
    UFUNCTION(BlueprintCallable) void FlashPerilous(float Seconds);
private:
    UPROPERTY() TObjectPtr<UProgressBar> WolfHealth;
    UPROPERTY() TObjectPtr<UProgressBar> WolfPosture;
    UPROPERTY() TObjectPtr<UProgressBar> BossHealth;
    UPROPERTY() TObjectPtr<UProgressBar> BossPosture;
    UPROPERTY() TObjectPtr<UTextBlock> BossName;
    UPROPERTY() TObjectPtr<UTextBlock> Lives;
    UPROPERTY() TObjectPtr<UTextBlock> Supplies;
    UPROPERTY() TObjectPtr<UTextBlock> AnnouncementLabel;
    UPROPERTY() TObjectPtr<UTextBlock> Perilous;
    UPROPERTY() TObjectPtr<UTextBlock> LockReticle;
    UPROPERTY() TObjectPtr<UTextBlock> ExecutionHint;
    UPROPERTY() TObjectPtr<UBorder> Menu;
    UPROPERTY() TObjectPtr<UTextBlock> MenuTitle;
    UPROPERTY() TObjectPtr<UButton> ResumeButton;
    UPROPERTY() TObjectPtr<UButton> ReviveButton;
    float PerilousRemaining = 0.f;
    UFUNCTION() void ResumeClicked();
    UFUNCTION() void RestartClicked();
    UFUNCTION() void ReviveClicked();
};
