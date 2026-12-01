#pragma once

#include "CoreMinimal.h"

struct FGenichiroInput
{
    double Now = 0;
    float Distance = 0, SelfAngle = 0, EnemyAngle = 0;
    float SelfRadius = 0, EnemyRadius = 0;
    float SelfHpRate = 1, EnemyHpRate = 1, SelfSp = 1000, SelfSpRate = 1, EnemySpRate = 1;
    int32 Ninsatsu = 0, ActiveEffect = 0, InactiveEffect = 0;
    bool bGuarding = false, bAttacking = false, bParry = false, bShot = false, bShoot = false, bUseItem = false, bLadder = false;
    TSet<int32> SelfEffects, EnemyEffects;
    // Return the free distance in metres, with positive angles to the right.
    TFunction<float(float, float)> SpaceDistance;
};

struct FGenichiroWrite
{
    bool bTimer = false;
    int32 Index = 0;
    double Value = 0;
    int32 Timing = 0;
};

struct FGenichiroGoal
{
    FString Type;
    TArray<double> Args;
    TArray<FGenichiroWrite> Writes;
};

class SEKIROBATTLE_API FGenichiroScript
{
public:
    FGenichiroScript();
    ~FGenichiroScript();
    FGenichiroScript(const FGenichiroScript&) = delete;
    FGenichiroScript& operator=(const FGenichiroScript&) = delete;
    bool Initialize(int32 ScriptId, int32 Seed, FString& Error);
    bool Run(const FGenichiroInput& Input, bool bInterrupt, TArray<FGenichiroGoal>& Out, FString& Error);
    void GoalSucceeded(const FGenichiroGoal& Goal, double Now);
    void GoalStarted(const FGenichiroGoal& Goal, double Now);
    void AnimationStarted(int32 Action, double Now);
    bool LastHandled() const;
    int32 SelectedSlot() const;
    bool SelectedKengeki() const;
    const TArray<int64>& Weights() const;
    bool Observes(bool bSelf, int32 Effect) const;
private:
    struct FImpl;
    TUniquePtr<FImpl> Impl;
};
