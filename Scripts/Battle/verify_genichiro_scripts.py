"""Compare the packaged Goal adapter with the fork's checked-in decision fixtures.

Usage: python verify_genichiro_scripts.py --lua C:/tools/lua50.exe
Use Lua 5.0 on a 64-bit host with four-byte VM instructions. The UE-side
automation test Sekiro.Battle.GenichiroScript separately exercises native bindings.
"""
import argparse
import json
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[2]
AI = ROOT / "Content/Sekiro/Genichiro/AI_Source"
COMMON = ("ai_define", "goal_list", "common_battle_func", "common_func_FDP", "common_func_NTC")

HOST = """
local actions = {}
local weights
function HostRandomInt(lo,hi)
    if test == 'combo_high_roll' and hi == 100 then return 100 end
    return lo
end
function HostRandomFloat(lo,hi) return lo end
function HostObserve() end
function HostSpace(angle,dist)
    if test == 'blocked_space' then return 0 else return dist end
end
function HostAdd(name,args)
    assert(name)
    if name == 'Clear' then table.insert(actions,'clear')
    elseif args[2] and args[2] >= 3000 then
        table.insert(actions,'GOAL_COMMON_'..name..':'..args[1]..':'..args[2])
    end
    return table.getn(actions)
end
function HostWrite() end
function HostChosen(clash,slot,t)
    -- A no-action clash can fall through to a second, ordinary draw. The
    -- original pool fixture sampled the first draw.
    if weights then return end
    weights={}
    for i=1,50 do
        if t[i]>0 then table.insert(weights,i..':'..string.format('%.0f',t[i])) end
    end
end
local snapshot = {Now=20,Distance=4,SelfAngle=0,EnemyAngle=0,SelfRadius=.4,EnemyRadius=.4,
    SelfSp=1000,SelfHpRate=1,EnemyHpRate=1,SelfSpRate=1,EnemySpRate=1,Ninsatsu=0,
    ActiveEffect=0,InactiveEffect=0,bAttacking=false,bGuarding=false,bLadder=false,
    bParry=false,bShoot=false,bShot=false,bUseItem=false,SelfEffects={[200004]=true},EnemyEffects={}}
BridgeWrite(false,7,1,snapshot.Now)
if test == 'opening' then BridgeWrite(false,7,0,snapshot.Now)
elseif test == 'behind' then snapshot.SelfAngle=180
elseif test == 'low_sp' then snapshot.SelfSp=0
elseif test == 'recent_attack' then
    for id=3000,3103 do BridgePlayed(id,snapshot.Now) end
elseif test == 'use_item_attacking' then snapshot.bAttacking=true
elseif test == 'use_item_phase_block' then snapshot.Ninsatsu=2;snapshot.SelfEffects[200051]=true
elseif test == 'damage_reaction' then snapshot.ActiveEffect=5029 end
local function suffix(prefix)
    if string.sub(test,1,string.len(prefix))==prefix then
        return tonumber(string.sub(test,string.len(prefix)+1))
    end
end
if suffix('distance_') then snapshot.Distance=suffix('distance_') end
if suffix('target_effect_') then snapshot.EnemyEffects[suffix('target_effect_')]=true end
if suffix('self_effect_') then snapshot.SelfEffects[suffix('self_effect_')]=true end
if suffix('active_timer_') then BridgeWrite(true,suffix('active_timer_'),10,snapshot.Now) end
snapshot.bUseItem=string.sub(test,1,8)=='use_item'
BridgeRun(snapshot,snapshot.bUseItem or test=='damage_reaction')
if wantWeights then print(table.concat(weights or {},','))
else print(table.concat(actions,',')) end
"""

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--lua", required=True)
    args = parser.parse_args()
    cases = json.loads((AI / "decision_comparison.json").read_text(encoding="utf-8-sig"))["cases"]
    passed = 0
    errors = []
    for case in cases:
        actor = str(case["character"])
        if actor not in {"710000", "711000"}:
            continue
        name, weights, actions = case["original"].split("|")
        # Timer writes are observed by repeated calls in the UE test; the host
        # fixture compares the actual weighted pool or the issued subgoals.
        expected = weights or ",".join(op for op in actions.split(",") if not op.startswith("timer:"))
        chunks = [AI / f"OriginalBytecode/common/{n}.lua" for n in COMMON]
        chunks += [ROOT / "Content/Sekiro/BattleRuntime/GoalAdapter.lua",
                   AI / f"OriginalBytecode/characters/{actor}_battle.lua"]
        load = "\n".join(f"dofile({json.dumps(p.as_posix(), ensure_ascii=False)})" for p in chunks)
        command = f"test={json.dumps(name)};wantWeights={'true' if weights else 'false'}\n{load}\n{HOST}"
        run = subprocess.run([args.lua, "-e", command], capture_output=True, text=True)
        actual = run.stdout.strip()
        if run.returncode or actual != expected:
            errors.append(f"{actor} {name}: expected {expected!r}; got {actual!r} {run.stderr.strip()}")
        else:
            passed += 1
    for error in errors:
        print(error)
    print(f"{passed}/{passed + len(errors)} original-script cases matched")
    return bool(errors)

if __name__ == "__main__":
    raise SystemExit(main())
