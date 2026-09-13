#pragma once
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "BattleAssetBuilder.generated.h"

UCLASS()
class SEKIROBATTLEEDITOR_API UBattleAssetBuilder : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable, Category="Battle|Editor") static bool BuildBattleAssets(const FString& ManifestFilename);
    UFUNCTION(BlueprintCallable, Category="Battle|Editor") static FString ValidateBattleAssets();
};
