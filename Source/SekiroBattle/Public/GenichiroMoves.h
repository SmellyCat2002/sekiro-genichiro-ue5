#pragma once

#include "CoreMinimal.h"

class UBattleCharacterData;

namespace GenichiroMoves
{
    // Reserve every script move before combat. Resolving moves then preserves references into Moves.
    void Prepare(UBattleCharacterData& Data, int32 Phase);
    FName Resolve(UBattleCharacterData& Data, int32 Phase, int32 Id);
    int32 AnimationId(FName Move);
    int32 EventAnimationId(int32 Phase, int32 Id);
    bool CanChain(int32 Phase, int32 Id, int32 JumpTableId, float PreviousTime, float CurrentTime);
}
