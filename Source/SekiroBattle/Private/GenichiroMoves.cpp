#include "GenichiroMoves.h"
#include "BattleTypes.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Misc/EngineVersionComparison.h"

namespace
{
    struct FTaeMove
    {
        int32 Id, Clip, EventSource, Offset, Count;
    };
    struct FTaeInterval
    {
        float Start, End;
        int32 Kind; // 1/2/3 are contact, projectile and peril cue. 23/78/79/86 are AI transitions.
        EBattleAttack Attack = EBattleAttack::Slash;
    };

#include "GenichiroMoveTable.inl"

    TConstArrayView<FTaeMove> MovesFor(int32 Phase)
    {
        if (Phase >= 2) return MakeArrayView(C7110Moves);
        return MakeArrayView(C7100Moves);
    }

    const FTaeMove* FindMove(int32 Phase, int32 Id)
    {
        for (const FTaeMove& M : MovesFor(Phase))
            if (M.Id == Id) return &M;
        return nullptr;
    }

    TConstArrayView<FTaeInterval> EventsFor(int32 Phase, const FTaeMove& Move)
    {
        const FTaeInterval* Events = Phase >= 2 ? C7110Events : C7100Events;
        return MakeArrayView(Events + Move.Offset, Move.Count);
    }

    FName MoveName(int32 Id)
    {
        return FName(*FString::Printf(TEXT("SourceAnim_%d"), Id));
    }

    FTransform SampleBone(const UAnimSequence& Sequence, int32 Bone, double Time)
    {
        // Unanimated bones can be omitted from the compressed track map.
        FTransform Local = Sequence.GetSkeleton()->GetReferenceSkeleton().GetRefBonePose()[Bone];
#if UE_VERSION_OLDER_THAN(5, 5, 0)
        Sequence.GetBoneTransform(Local, FSkeletonPoseBoneIndex(Bone), Time, false);
#else
        Sequence.GetBoneTransform(Local, FSkeletonPoseBoneIndex(Bone), FAnimExtractContext(Time), false);
#endif
        return Local;
    }

    struct FSocketChain
    {
        TArray<int32> Bones;
        FVector Offset = FVector::ZeroVector;

        bool Init(const USkeletalMesh& Mesh, const FReferenceSkeleton& Ref, FName Name)
        {
            const USkeletalMeshSocket* Socket = Mesh.FindSocket(Name);
            if (Socket) Offset = Socket->RelativeLocation;
            int32 Bone = Ref.FindBoneIndex(Socket ? Socket->BoneName : Name);
            if (Bone == INDEX_NONE) return false;
            // The montage extracts movement of the root bone. Apply only the locked root here.
            while (Bone > 0)
            {
                Bones.Add(Bone);
                Bone = Ref.GetParentIndex(Bone);
            }
            return true;
        }

        FVector At(const UAnimSequence& Sequence, double Time, const FTransform& Root) const
        {
            FVector Point = Offset;
            for (const int32 Bone : Bones)
            {
                Point = SampleBone(Sequence, Bone, Time).TransformPosition(Point);
            }
            return Root.TransformPosition(Point);
        }
    };

    bool SampleBlade(FBattleMove& Move, const UAnimSequence& Sequence, const UBattleCharacterData& Data)
    {
        const FReferenceSkeleton& Ref = Sequence.GetSkeleton()->GetReferenceSkeleton();
        FSocketChain Base, Tip;
        if (!Base.Init(*Data.Mesh, Ref, Data.BladeBase) || !Tip.Init(*Data.Mesh, Ref, Data.BladeTip)) return false;
        const FTransform LockedRoot = SampleBone(Sequence, 0, 0.0);

        // Sample only time spans used by TraceWindow. Its interpolator expects sorted timestamps.
        TArray<float> Times;
        for (const FBattleWindow& Window : Move.Windows)
        {
            Times.Add(Window.Start);
            for (int32 Frame = FMath::FloorToInt(Window.Start * 120.f) + 1; Frame / 120.f < Window.End; ++Frame)
                Times.Add(Frame / 120.f);
            Times.Add(Window.End);
        }
        Times.Sort();
        Move.Blade.Reset(Times.Num());
        for (const float Time : Times)
        {
            if (!Move.Blade.IsEmpty() && Time == Move.Blade.Last().Time) continue;
            FBattleBladeSample& Sample = Move.Blade.AddDefaulted_GetRef();
            Sample.Time = Time;
            Sample.Base = Base.At(Sequence, Time, LockedRoot);
            Sample.Tip = Tip.At(Sequence, Time, LockedRoot);
        }
        return !Move.Blade.IsEmpty();
    }
}

void GenichiroMoves::Prepare(UBattleCharacterData& Data, int32 Phase)
{
    for (const FTaeMove& Source : MovesFor(Phase))
        Data.Moves.FindOrAdd(MoveName(Source.Id));
}

int32 GenichiroMoves::AnimationId(FName Move)
{
    const FString Name = Move.ToString();
    constexpr int32 PrefixLength = 11; // "SourceAnim_"
    return Name.StartsWith(TEXT("SourceAnim_")) ? FCString::Atoi(*Name + PrefixLength) : INDEX_NONE;
}

int32 GenichiroMoves::EventAnimationId(int32 Phase, int32 Id)
{
    const FTaeMove* Source = FindMove(Phase, Id);
    return Source ? Source->EventSource : Id;
}

bool GenichiroMoves::CanChain(int32 Phase, int32 Id, int32 JumpTableId, float PreviousTime, float CurrentTime)
{
    const FTaeMove* Source = FindMove(Phase, Id);
    if (!Source || JumpTableId < 23) return false;
    for (const FTaeInterval& Event : EventsFor(Phase, *Source))
        if (Event.Kind == JumpTableId && CurrentTime >= Event.Start && PreviousTime < Event.End) return true;
    return false;
}

FName GenichiroMoves::Resolve(UBattleCharacterData& Data, int32 Phase, int32 Id)
{
    const FTaeMove* Source = FindMove(Phase, Id);
    const FName Name = MoveName(Id);
    FBattleMove* Slot = Data.Moves.Find(Name);
    if (!Source || !Slot || !Data.Mesh) return NAME_None;
    if (Slot->Montage) return Name;

    const TCHAR* Character = Phase >= 2 ? TEXT("c7110") : TEXT("c7100");
    const FString ObjectName = FString::Printf(TEXT("A_%s_a000_%06d"), Character, Source->Clip);
    const FString Package = FString::Printf(TEXT("/Game/Sekiro/Genichiro/Animations/%s/%s"), Character, *ObjectName);
    // Use authored combat feedback where the original movement clip is the same.
    FBattleMove Move;
    for (const auto& Pair : Data.Moves)
    {
        if (Pair.Value.Montage && Pair.Value.Source == Package && AnimationId(Pair.Key) == INDEX_NONE)
        {
            Move = Pair.Value;
            break;
        }
    }
    const FString ObjectPath = Package + TEXT(".") + ObjectName;
    UAnimSequence* Original = LoadObject<UAnimSequence>(nullptr, *ObjectPath);
    if (!Original || Original->GetSkeleton() != Data.Mesh->GetSkeleton())
    {
        UE_LOG(LogTemp, Warning, TEXT("Cannot resolve Genichiro %s action %d to %s on the current skeleton"), Character, Id, *ObjectPath);
        return NAME_None;
    }
    // Preserve the full original motion and playback rate, including motion-only imports.
    // The curated montages can have clipped ranges and scaled root tracks.
    const FName TransientName = MakeUniqueObjectName(GetTransientPackage(), Original->GetClass(), Original->GetFName());
    UAnimSequence* Sequence = DuplicateObject<UAnimSequence>(Original, GetTransientPackage(), TransientName);
    if (!Sequence) return NAME_None;
    Sequence->bEnableRootMotion = true;
    Sequence->bForceRootLock = true;
    Sequence->RootMotionRootLock = ERootMotionRootLock::AnimFirstFrame;
    Move.Id = Name;
    Move.Source = Package;
    Move.PlayRate = 1.f;
    Move.Duration = Sequence->GetPlayLength();
    Move.CancelAt = Move.Duration;
    Move.BufferAt = Move.Duration;
    Move.JumpAt = -1.f;
    Move.EffectAt = -1.f;
    Move.State = (Id >= 5200 && Id < 5300) ? EBattleState::Dodging : EBattleState::Attacking;
    Move.Windows.Reset();
    Move.Projectiles.Reset();
    Move.ProjectileTypes.Reset();
    Move.Attack = EBattleAttack::Slash;
    Move.PerilAt = -2.f;
    Move.Blade.Reset();
    for (const FTaeInterval& Hit : EventsFor(Phase, *Source))
    {
        if (Hit.Kind == 3) Move.PerilAt = Hit.Start;
        else if (Hit.Kind == 2)
        {
            Move.Projectiles.Add(Hit.Start);
            Move.ProjectileTypes.Add(Hit.Attack);
            Move.Attack = Hit.Attack;
        }
        else if (Hit.Kind == 1)
        {
            FBattleWindow& Window = Move.Windows.AddDefaulted_GetRef();
            Window.Start = Hit.Start;
            Window.End = Hit.End;
            Window.bOverrideAttack = true;
            Window.Attack = Hit.Attack;
            if (Hit.Attack != EBattleAttack::Slash) Move.Attack = Hit.Attack;
        }
    }
    if (!Move.Windows.IsEmpty() && !SampleBlade(Move, *Sequence, Data))
    {
        UE_LOG(LogTemp, Warning, TEXT("Missing sword sockets for Genichiro %s action %d"), Character, Id);
        return NAME_None;
    }
    Move.Montage = UAnimMontage::CreateSlotAnimationAsDynamicMontage(Sequence, TEXT("DefaultSlot"), .08f, .12f, 1.f, 1, -1.f, 0.f);
    if (!Move.Montage) return NAME_None;
    *Slot = MoveTemp(Move);
    return Name;
}
