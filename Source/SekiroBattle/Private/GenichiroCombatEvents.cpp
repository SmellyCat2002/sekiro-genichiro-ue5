#include "BattleCombatComponent.h"
#include "BattleCharacter.h"
#include "GenichiroBrainComponent.h"
#include "GenichiroMoves.h"
#include "Algo/BinarySearch.h"

namespace
{
struct FScriptWindow { int64 Key; int32 Begin, End, Effect; };
struct FAttackResponse { int64 Key; int32 Begin, End, Guard, JustGuard, Bound, JustBound, DamageLevel; };
#include "GenichiroEventTable.inl"

constexpr int32 ShieldBlock = -1;
constexpr int32 RequestAI = -2;
constexpr int64 BankStride = 1000000;

template<typename T, SIZE_T N>
TConstArrayView<T> ForAnimation(const T (&Table)[N], int64 Key)
{
    const int32 First = Algo::LowerBoundBy(Table, Key, &T::Key);
    int32 Last = First;
    while (Last < int32(N) && Table[Last].Key == Key) ++Last;
    return MakeArrayView(Table + First, Last - First);
}

bool CanInterruptCombat(EBattleState State)
{
    return State != EBattleState::Dead && State != EBattleState::Paired &&
        State != EBattleState::DeathblowReady && State != EBattleState::Victory && State != EBattleState::Transition;
}

int64 BossAnimationKey(int32 Phase, int32 Animation)
{
    return (Phase == 2 ? 7110LL : 7100LL) * BankStride + GenichiroMoves::EventAnimationId(Phase, Animation);
}
}

void UBattleCombatComponent::CollectScriptEffects(TSet<int32>& Out) const
{
    if (Character && Character->bBoss)
    {
        if (Character->Phase == 2) { for (int32 Id : TomoeInitialEffects) Out.Add(Id); }
        else { for (int32 Id : ArmoredInitialEffects) Out.Add(Id); }
    }
    Out.Append(ScriptWindowEffects);
}

bool UBattleCombatComponent::IsScriptGuarding() const
{
    return bScriptGuardWindow && CanInterruptCombat(State);
}

bool UBattleCombatComponent::IsScriptDeflecting() const
{
    return IsScriptGuarding() && ScriptWindowEffects.Contains(200220);
}

bool UBattleCombatComponent::CancelScriptMove()
{
    if (!CanInterruptCombat(State)) return false;
    const int32 CanceledSerial = AttackSerial;
    StopMove(.07f);
    if (AttackSerial != CanceledSerial) return false;
    SetState(EBattleState::Free);
    return true;
}

void UBattleCombatComponent::SendScriptEvent(FName Kind, int32 EffectId)
{
    if (!Character) return;
    ABattleCharacter* Boss = Character->bBoss ? Character.Get() : Character->Opponent.Get();
    if (Boss && Boss->bBoss && Boss->Brain) Boss->Brain->OnScriptEvent(Kind, EffectId, Boss != Character.Get());
}

void UBattleCombatComponent::StartScriptTimeline(const FBattleMove& Move)
{
    if (!Character) return;
    if (Character->bBoss)
    {
        const int32 GenichiroId = GenichiroMoves::AnimationId(Move.Id);
        ScriptTimelineKey = BossAnimationKey(Character->Phase, GenichiroId > 0 ? GenichiroId : FCString::Atoi(*Move.Source.Right(6)));
    }
    else
    {
        // Asset basenames end in a bank and a six-digit animation, e.g. a050_300020.
        const FString Suffix = Move.Source.Right(11);
        if (Suffix.Len() != 11 || Suffix[0] != 'a' || Suffix[4] != '_') return;
        ScriptTimelineKey = FCString::Atoi(*Suffix.Mid(1,3)) * BankStride + FCString::Atoi(*Suffix.Right(6));
    }
    AdvanceScriptTimeline(-1.f / 30.f, 0);
}

void UBattleCombatComponent::StopScriptTimeline()
{
    ScriptTimelineKey = AdditiveTimelineKey = -1;
    AdditiveTime = 0;
    SampleScriptEffects(0, 0);
}

void UBattleCombatComponent::SampleScriptEffects(float Time, float OverlayTime)
{
    TSet<int32> Next;
    bScriptGuardWindow = false;
    auto Sample = [&](int64 Key, float Seconds)
    {
        // Compare in seconds using the same float expression as boundary generation.
        for (const FScriptWindow& W : ForAnimation(ScriptWindows, Key))
        {
            if (Seconds < W.Begin / 30.f || Seconds >= W.End / 30.f) continue;
            if (W.Effect == ShieldBlock) bScriptGuardWindow = true;
            if (W.Effect > 0) Next.Add(W.Effect);
        }
    };
    Sample(ScriptTimelineKey, Time);
    Sample(AdditiveTimelineKey, OverlayTime);
    TArray<int32> Ended = ScriptWindowEffects.Difference(Next).Array();
    TArray<int32> Started = Next.Difference(ScriptWindowEffects).Array();
    ScriptWindowEffects = MoveTemp(Next);
    Ended.Sort();
    Started.Sort();
    const int32 Serial = AttackSerial;
    const int64 Key = ScriptTimelineKey;
    for (int32 Id : Ended)
    {
        SendScriptEvent(TEXT("InactivateSpecialEffect"), Id);
        if (Serial != AttackSerial || Key != ScriptTimelineKey) return;
    }
    for (int32 Id : Started)
    {
        SendScriptEvent(TEXT("ActivateSpecialEffect"), Id);
        if (Serial != AttackSerial || Key != ScriptTimelineKey) return;
    }
}

void UBattleCombatComponent::AdvanceScriptTimeline(float From, float To)
{
    if (ScriptTimelineKey < 0) return;
    const int32 Serial = AttackSerial;
    const int64 Key = ScriptTimelineKey;
    // Visit every edge, including a window that starts and ends inside one UE tick.
    // Read all co-timed tags before dispatching an event that queries them.
    const float OverlayStart = AdditiveTime;
    const float OverlayOrigin = From - OverlayStart;
    TArray<float, TInlineAllocator<12>> Boundaries;
    TArray<float, TInlineAllocator<2>> Parry;
    auto Edges = [&](int64 Clip, float Origin)
    {
        for (const FScriptWindow& W : ForAnimation(ScriptWindows, Clip))
        {
            const float Start = Origin + W.Begin / 30.f;
            const float End = Origin + W.End / 30.f;
            if (From < Start && Start <= To)
            {
                Boundaries.AddUnique(Start);
                if (W.Effect == RequestAI) Parry.AddUnique(Start);
            }
            if (From < End && End <= To) Boundaries.AddUnique(End);
        }
    };
    Edges(Key, 0);
    if (AdditiveTimelineKey >= 0) Edges(AdditiveTimelineKey, OverlayOrigin);
    Boundaries.AddUnique(To);
    Boundaries.Sort();
    for (float At : Boundaries)
    {
        AdditiveTime = FMath::Max(0.f, At - OverlayOrigin);
        SampleScriptEffects(At, AdditiveTime);
        if (Serial != AttackSerial || Key != ScriptTimelineKey) return;
        if (Parry.Contains(At)) SendScriptEvent(TEXT("ParryTiming"));
        if (Serial != AttackSerial || Key != ScriptTimelineKey) return;
    }
}

void UBattleCombatComponent::ResolveScriptClash(UBattleCombatComponent& Defender, EBattleResult Result, int64 AttackKey, float HitTime)
{
    if (Result != EBattleResult::Block && Result != EBattleResult::Deflect) return;
    UBattleCombatComponent& Boss = Character->bBoss ? *this : Defender;
    if (!Boss.Character || !Boss.Data || !CanInterruptCombat(Boss.State)) return;
    const bool bJust = Result == EBattleResult::Deflect;
    for (const FAttackResponse& R : ForAnimation(AttackResponses, AttackKey))
    {
        if (HitTime < R.Begin / 30.f - .001f || HitTime > R.End / 30.f + .001f) continue;
        int32 Reaction = 0;
        const int32 Phase = Boss.Character->Phase;
        if (&Boss == &Defender)
        {
            const int32 Direction = bJust ? R.JustGuard : R.Guard;
            if (Direction != 1 && Direction != 2) return;
            // The castle's 71001000 and 71100000 both use guardLevel 4.
            // c9997.guard_damage_table maps that column's 0 to none, 8 to
            // additive damage, 1/2 to a small guard and the other levels to large.
            if (R.DamageLevel == 0 || R.DamageLevel == 8) return;
            const int32 Special = Boss.ScriptWindowEffects.Contains(200230) ? 2 :
                Boss.ScriptWindowEffects.Contains(200231) ? 4 : 0;
            const int32 Base = (bJust ? 8400 : 8500) + Direction - 1;
            if (Special && !GenichiroMoves::Resolve(*Boss.Data, Phase, Base + Special).IsNone()) Reaction = Base + Special;
            else if (bJust || R.DamageLevel <= 2) Reaction = Base;
            else if (R.DamageLevel == 7 && !GenichiroMoves::Resolve(*Boss.Data, Phase, 8520 + Direction - 1).IsNone())
                Reaction = 8520 + Direction - 1;
            else Reaction = 8510 + Direction - 1;
        }
        else
        {
            const int32 Direction = bJust ? R.JustBound : R.Bound;
            if (Direction >= 11 && Direction <= 14)
            {
                // c9997 runs these as additive reactions: 9700 may raise 3710030
                // while 3710032 from the original attack is still on the actor.
                Boss.AdditiveTimelineKey = BossAnimationKey(Phase, (bJust ? 9600 : 9700) + Direction - 11);
                Boss.AdditiveTime = 0;
                Boss.SampleScriptEffects(Boss.MoveTime, 0);
                return;
            }
            if (Direction != 1 && Direction != 2) return;
            Reaction = (bJust ? 8600 : 8700) + Direction - 1;
        }
        const FName Id = GenichiroMoves::Resolve(*Boss.Data, Phase, Reaction);
        const int32 BeforeReaction = Boss.AttackSerial;
        if (!Id.IsNone() && Boss.StartMove(Id, true) && Boss.ActiveMoveId == Id && Boss.AttackSerial == BeforeReaction + 1)
            Boss.Character->Brain->OnScriptClash();
        return;
    }
}
