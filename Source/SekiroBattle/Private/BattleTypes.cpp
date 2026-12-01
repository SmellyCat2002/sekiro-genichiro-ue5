#include "BattleTypes.h"

EBattleResult BattleRules::Resolve(EBattleAttack Attack, const FBattleDefense& D)
{
    if (!D.bCanReceive) return EBattleResult::Miss;
    if (Attack == EBattleAttack::Lightning)
    {
        if (D.bAirborne) return EBattleResult::LightningCatch;
        return D.bInvulnerable ? EBattleResult::Miss : EBattleResult::Hit;
    }
    if (Attack == EBattleAttack::Thrust && D.bFacing && D.bMikiri) return EBattleResult::Mikiri;
    if (D.bInvulnerable) return EBattleResult::Miss;
    if (Attack == EBattleAttack::Grab) return EBattleResult::Hit;
    if (Attack == EBattleAttack::Sweep) return D.bAirborne ? EBattleResult::JumpAvoid : EBattleResult::Hit;
    if (D.bFacing && D.bDeflecting) return EBattleResult::Deflect;
    if (D.bFacing && D.bGuarding && Attack != EBattleAttack::Thrust) return EBattleResult::Block;
    return EBattleResult::Hit;
}

bool BattleRules::CrossesWindow(float Previous, float Current, const FBattleWindow& W)
{
    return Current >= W.Start && Previous <= W.End && Current > Previous;
}

float BattleRules::DeflectWindow(int32 RecentPresses)
{
    return FMath::Max(0.065f, 0.22f - FMath::Max(0, RecentPresses - 1) * 0.045f);
}

float BattleRules::RecoveryRate(float HealthFraction, float BaseRate, bool bGuarding)
{
    return BaseRate * FMath::Lerp(0.08f, 1.f, FMath::Clamp(HealthFraction, 0.f, 1.f)) * (bGuarding ? 2.f : 1.f);
}
