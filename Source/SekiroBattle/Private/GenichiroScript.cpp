#include "GenichiroScript.h"

#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

extern "C" {
#include "Lua50/lua.h"
}

namespace
{
struct FChunk
{
    const char* Bytes;
    size_t Size;
};

const char* ReadChunk(lua_State*, void* Data, size_t* Size)
{
    FChunk& Chunk = *static_cast<FChunk*>(Data);
    *Size = Chunk.Size;
    Chunk.Size = 0;
    return *Size ? Chunk.Bytes : nullptr;
}

bool ReadLuaError(lua_State* L, int Status, FString& Error)
{
    if (!Status) return true;
    const char* Message = lua_tostring(L, -1);
    Error = Message ? UTF8_TO_TCHAR(Message) : TEXT("Lua error without message");
    lua_pop(L, 1);
    return false;
}

bool LoadChunk(lua_State* L, const FString& RelativePath, FString& Error)
{
    const FString Path = FPaths::ProjectContentDir() / RelativePath;
    TArray<uint8> Bytes;
    if (!FFileHelper::LoadFileToArray(Bytes, *Path))
    {
        Error = FString::Printf(TEXT("Cannot read %s"), *Path);
        return false;
    }
    FChunk Chunk{reinterpret_cast<const char*>(Bytes.GetData()), static_cast<size_t>(Bytes.Num())};
    return ReadLuaError(L, lua_load(L, ReadChunk, &Chunk, TCHAR_TO_UTF8(*RelativePath)), Error)
        && ReadLuaError(L, lua_pcall(L, 0, 0, 0), Error);
}

void SetNumber(lua_State* L, const char* Key, double Value)
{
    lua_pushstring(L, Key);
    lua_pushnumber(L, Value);
    lua_settable(L, -3);
}

void SetBool(lua_State* L, const char* Key, bool Value)
{
    lua_pushstring(L, Key);
    lua_pushboolean(L, Value);
    lua_settable(L, -3);
}

void SetEffects(lua_State* L, const char* Key, const TSet<int32>& Values)
{
    lua_pushstring(L, Key);
    lua_newtable(L);
    for (const int32 Value : Values)
    {
        lua_pushboolean(L, 1);
        lua_rawseti(L, -2, Value);
    }
    lua_settable(L, -3);
}

void PushInput(lua_State* L, const FGenichiroInput& In)
{
    lua_newtable(L);
    SetNumber(L, "Now", In.Now);
    SetNumber(L, "Distance", In.Distance);
    SetNumber(L, "SelfAngle", In.SelfAngle);
    SetNumber(L, "EnemyAngle", In.EnemyAngle);
    SetNumber(L, "SelfRadius", In.SelfRadius);
    SetNumber(L, "EnemyRadius", In.EnemyRadius);
    SetNumber(L, "SelfSp", In.SelfSp);
    SetNumber(L, "SelfSpRate", In.SelfSpRate);
    SetNumber(L, "EnemySpRate", In.EnemySpRate);
    SetNumber(L, "SelfHpRate", In.SelfHpRate);
    SetNumber(L, "EnemyHpRate", In.EnemyHpRate);
    SetNumber(L, "Ninsatsu", In.Ninsatsu);
    SetNumber(L, "ActiveEffect", In.ActiveEffect);
    SetNumber(L, "InactiveEffect", In.InactiveEffect);
    SetBool(L, "bGuarding", In.bGuarding);
    SetBool(L, "bAttacking", In.bAttacking);
    SetBool(L, "bParry", In.bParry);
    SetBool(L, "bShot", In.bShot);
    SetBool(L, "bShoot", In.bShoot);
    SetBool(L, "bUseItem", In.bUseItem);
    SetBool(L, "bLadder", In.bLadder);
    SetEffects(L, "SelfEffects", In.SelfEffects);
    SetEffects(L, "EnemyEffects", In.EnemyEffects);
}
}

struct FGenichiroScript::FImpl
{
    lua_State* L = nullptr;
    FRandomStream Random;
    const FGenichiroInput* Input = nullptr;
    TArray<FGenichiroGoal>* Output = nullptr;
    TSet<int32> ObserveSelf, ObserveEnemy;
    bool bHandled = false;
    int32 Slot = 0;
    bool bClash = false;
    TArray<int64> LastWeights;

    ~FImpl() { if (L) lua_close(L); }

    static FImpl& From(lua_State* State)
    {
        return *static_cast<FImpl*>(lua_touserdata(State, lua_upvalueindex(1)));
    }
    void Bind(const char* Name, lua_CFunction Function)
    {
        lua_pushlightuserdata(L, this);
        lua_pushcclosure(L, Function, 1);
        lua_setglobal(L, Name);
    }
    static int RandomInt(lua_State* State)
    {
        const int64 Low = static_cast<int64>(lua_tonumber(State, 1));
        const int64 High = static_cast<int64>(lua_tonumber(State, 2));
        // Both original draw helpers call (1,0) for an empty candidate table.
        // Returning its lower bound skips all zero-weight slots.
        if (High <= Low) lua_pushnumber(State, static_cast<double>(Low));
        else
        {
            FRandomStream& Rng = From(State).Random;
            // Tomoe assigns a trillion points to a single slot. Generate the
            // draw in double precision, using 53 random mantissa bits.
            const uint64 Upper = Rng.GetUnsignedInt();
            const uint64 Lower = Rng.GetUnsignedInt();
            const double Fraction = double((Upper << 21) | (Lower >> 11)) / 9007199254740992.0;
            const int64 Offset = static_cast<int64>(Fraction * double(High - Low + 1));
            lua_pushnumber(State, static_cast<double>(FMath::Min(High, Low + Offset)));
        }
        return 1;
    }
    static int RandomFloat(lua_State* State)
    {
        lua_pushnumber(State, From(State).Random.FRandRange(lua_tonumber(State, 1), lua_tonumber(State, 2)));
        return 1;
    }
    static int Space(lua_State* State)
    {
        const auto& Check = From(State).Input->SpaceDistance;
        const float Distance = static_cast<float>(lua_tonumber(State, 2));
        lua_pushnumber(State, Check ? Check(static_cast<float>(lua_tonumber(State, 1)), Distance) : 0.f);
        return 1;
    }
    static int Observe(lua_State* State)
    {
        FImpl& Self = From(State);
        (lua_toboolean(State, 1) ? Self.ObserveSelf : Self.ObserveEnemy).Add(static_cast<int32>(lua_tonumber(State, 2)));
        return 0;
    }
    static int Chosen(lua_State* State)
    {
        FImpl& Self = From(State);
        Self.bClash = lua_toboolean(State, 1) != 0;
        Self.Slot = static_cast<int32>(lua_tonumber(State, 2));
        for (int32 I = 1; I <= 50; ++I)
        {
            lua_rawgeti(State, 3, I);
            Self.LastWeights[I] = static_cast<int64>(lua_tonumber(State, -1));
            lua_pop(State, 1);
        }
        return 0;
    }
    static int Add(lua_State* State)
    {
        const char* Name = lua_tostring(State, 1);
        if (!Name)
        {
            lua_pushliteral(State, "Unmapped subgoal id");
            return lua_error(State);
        }
        TArray<FGenichiroGoal>& Goals = *From(State).Output;
        FGenichiroGoal& Goal = Goals.AddDefaulted_GetRef();
        Goal.Type = UTF8_TO_TCHAR(Name);
        lua_pushliteral(State, "n");
        lua_gettable(State, 2);
        const int32 Count = static_cast<int32>(lua_tonumber(State, -1));
        lua_pop(State, 1);
        for (int32 Index = 1; Index <= Count; ++Index)
        {
            lua_rawgeti(State, 2, Index);
            Goal.Args.Add(lua_type(State, -1) == LUA_TBOOLEAN ? double(lua_toboolean(State, -1)) : lua_tonumber(State, -1));
            lua_pop(State, 1);
        }
        lua_pushnumber(State, Goals.Num()-1);
        return 1;
    }
    static int Write(lua_State* State)
    {
        TArray<FGenichiroGoal>& Goals = *From(State).Output;
        const int32 GoalIndex = static_cast<int32>(lua_tonumber(State, 1));
        if (!Goals.IsValidIndex(GoalIndex))
        {
            lua_pushliteral(State, "Unknown subgoal handle");
            return lua_error(State);
        }
        FGenichiroWrite& W = Goals[GoalIndex].Writes.AddDefaulted_GetRef();
        W.bTimer = lua_toboolean(State, 2) != 0;
        W.Index = static_cast<int32>(lua_tonumber(State, 3));
        W.Value = lua_tonumber(State, 4);
        W.Timing = static_cast<int32>(lua_tonumber(State, 5));
        return 0;
    }
    void CompleteCall(int32 Args)
    {
        FString Error;
        if (!ReadLuaError(L, lua_pcall(L, Args, 0, 0), Error))
            UE_LOG(LogTemp, Error, TEXT("Genichiro script notification failed: %s"), *Error);
    }
    void NotifyGoal(const FGenichiroGoal& Goal, double Now, int32 Timing)
    {
        for (const FGenichiroWrite& W : Goal.Writes)
        {
            if (W.Timing != Timing) continue;
            lua_getglobal(L, "BridgeWrite");
            lua_pushboolean(L, W.bTimer);
            lua_pushnumber(L, W.Index);
            lua_pushnumber(L, W.Value);
            lua_pushnumber(L, Now);
            CompleteCall(4);
        }
    }
};

FGenichiroScript::FGenichiroScript() = default;
FGenichiroScript::~FGenichiroScript() = default;

bool FGenichiroScript::Initialize(int32 ScriptId, int32 Seed, FString& Error)
{
    Impl.Reset();
    Error.Reset();
    if (ScriptId != 710000 && ScriptId != 711000)
    {
        Error = FString::Printf(TEXT("Unsupported battle goal %d"), ScriptId);
        return false;
    }
    auto Next = MakeUnique<FImpl>();
    Next->L = lua_open();
    if (!Next->L) { Error = TEXT("Could not allocate battle interpreter"); return false; }
    Next->Random.Initialize(Seed);
    Next->LastWeights.SetNumZeroed(51);
    Next->Bind("HostChosen", FImpl::Chosen);
    Next->Bind("HostRandomInt", FImpl::RandomInt);
    Next->Bind("HostRandomFloat", FImpl::RandomFloat);
    Next->Bind("HostSpace", FImpl::Space);
    Next->Bind("HostObserve", FImpl::Observe);
    Next->Bind("HostAdd", FImpl::Add);
    Next->Bind("HostWrite", FImpl::Write);
    const FString Base = TEXT("Sekiro/Genichiro/AI_Source/OriginalBytecode/");
    for (const TCHAR* File : { TEXT("ai_define"), TEXT("goal_list"), TEXT("common_battle_func"), TEXT("common_func_FDP"), TEXT("common_func_NTC") })
        if (!LoadChunk(Next->L, Base + TEXT("common/") + File + TEXT(".lua"), Error)) return false;
    if (!LoadChunk(Next->L, TEXT("Sekiro/BattleRuntime/GoalAdapter.lua"), Error)) return false;
    if (!LoadChunk(Next->L, Base + FString::Printf(TEXT("characters/%d_battle.lua"), ScriptId), Error)) return false;
    Impl = MoveTemp(Next);
    return true;
}

bool FGenichiroScript::Run(const FGenichiroInput& Input, bool bInterrupt, TArray<FGenichiroGoal>& Out, FString& Error)
{
    Out.Reset();
    Error.Reset();
    if (!Impl) { Error = TEXT("Battle script has not been initialized"); return false; }
    Impl->Input = &Input;
    Impl->Output = &Out;
    lua_State* L = Impl->L;
    lua_getglobal(L, "BridgeRun");
    PushInput(L, Input);
    lua_pushboolean(L, bInterrupt);
    const bool Ok = ReadLuaError(L, lua_pcall(L, 2, 1, 0), Error);
    Impl->Input = nullptr;
    Impl->Output = nullptr;
    if (!Ok)
    {
        Out.Reset();
        Impl.Reset();
        return false;
    }
    Impl->bHandled = lua_toboolean(L, -1) != 0;
    lua_pop(L, 1);
    return true;
}

void FGenichiroScript::GoalStarted(const FGenichiroGoal& Goal, double Now)
{
    if (Impl) Impl->NotifyGoal(Goal, Now, 0);
}

void FGenichiroScript::GoalSucceeded(const FGenichiroGoal& Goal, double Now)
{
    if (Impl) Impl->NotifyGoal(Goal, Now, 1);
}

void FGenichiroScript::AnimationStarted(int32 Action, double Now)
{
    if (!Impl) return;
    lua_getglobal(Impl->L, "BridgePlayed");
    lua_pushnumber(Impl->L, Action);
    lua_pushnumber(Impl->L, Now);
    Impl->CompleteCall(2);
}

bool FGenichiroScript::LastHandled() const { return Impl && Impl->bHandled; }
int32 FGenichiroScript::SelectedSlot() const { return Impl ? Impl->Slot : 0; }
bool FGenichiroScript::SelectedKengeki() const { return Impl && Impl->bClash; }
const TArray<int64>& FGenichiroScript::Weights() const
{
    static const TArray<int64> Empty;
    return Impl ? Impl->LastWeights : Empty;
}
bool FGenichiroScript::Observes(bool bSelf, int32 Effect) const
{
    return Impl && (bSelf ? Impl->ObserveSelf : Impl->ObserveEnemy).Contains(Effect);
}
