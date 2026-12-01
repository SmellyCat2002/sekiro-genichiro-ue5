-- The original chunks supply the decision functions and their constants.
-- Each character has its own interpreter, timers and numbered memory.
local ai = {}
local queue = {}
local numbers, strings, timers, lastActions = {}, {}, {}, {}
local input

function RegisterTableGoal(id, name) Goal = {} end
function REGISTER_GOAL_NO_UPDATE(id, value) end

function ai:GetNumber(slot) return numbers[slot] or 0 end
function ai:SetNumber(slot, value) numbers[slot] = value end
function ai:GetStringIndexedNumber(key) return strings[key] or 0 end
function ai:SetStringIndexedNumber(key, value) strings[key] = value end
function ai:GetTimer(slot) return (timers[slot] or 0) - input.Now end
function ai:IsFinishTimer(slot) return self:GetTimer(slot) <= 0 end
function ai:SetTimer(slot, seconds) timers[slot] = input.Now + seconds end
function ai:GetAttackPassedTime(id)
    if lastActions[id] then return input.Now - lastActions[id] end
    return 1000000
end

function ai:GetDist(target) return input.Distance end
function ai:GetMapHitRadius(target)
    if target == TARGET_SELF then return input.SelfRadius end
    return input.EnemyRadius
end
function ai:GetHpRate(target)
    if target == TARGET_SELF then return input.SelfHpRate end
    return input.EnemyHpRate
end
function ai:GetSpRate(target)
    if target == TARGET_SELF then return input.SelfSpRate end
    return input.EnemySpRate
end
function ai:GetSp(target) return input.SelfSp end
function ai:GetNinsatsuNum() return input.Ninsatsu end
function ai:IsStartAttack() return input.bAttacking end
function ai:IsTargetGuard(target) return input.bGuarding end
function ai:IsLadderAct(target) return input.bLadder end
function ai:IsInsideTargetRegion(target, region) return false end -- No M11 walk regions in the UE dojo.
function ai:GetExcelParam(key) return 0 end -- doAdmirer is read but unused by these two battle goals.

local function inside(angle, direction, span)
    local center = 0
    if direction == AI_DIR_TYPE_B then center = 180
    elseif direction == AI_DIR_TYPE_R then center = 90
    elseif direction == AI_DIR_TYPE_L then center = -90 end
    local delta = angle - center
    if delta > 180 then delta = delta - 360 end
    if delta < -180 then delta = delta + 360 end
    return delta >= -span / 2 and delta <= span / 2
end
function ai:IsInsideTarget(target, direction, span)
    return inside(input.SelfAngle, direction, span)
end
function ai:IsInsideTargetEx(observer, target, direction, span, distance)
    local angle = input.SelfAngle
    if observer == TARGET_ENE_0 then angle = input.EnemyAngle end
    return (distance == nil or input.Distance <= distance) and inside(angle, direction, span)
end
function ai:GetExistMeshOnLineDistSpecifyAngleEx(target, angle, distance, orientation, radius, offset)
    return HostSpace(angle, distance)
end
function ai:GetRandam_Int(low, high) return HostRandomInt(low, high) end
function ai:GetRandam_Float(low, high) return HostRandomFloat(low, high) end
function ai:HasSpecialEffectId(target, id)
    if target == TARGET_SELF then return input.SelfEffects[id] == true end
    return input.EnemyEffects[id] == true
end
function ai:AddObserveSpecialEffectAttribute(target,id) HostObserve(target == TARGET_SELF,id) end
-- The character scripts delete and register area 0 but have no matching observe-area branch.
function ai:DeleteObserve(id) end
function ai:AddObserveArea(id,...) end
function ai:IsInterupt(id)
    if id == INTERUPT_ParryTiming then return input.bParry end
    if id == INTERUPT_ShootImpact then return input.bShot end
    if id == INTERUPT_Shoot then return input.bShoot end
    if id == INTERUPT_UseItem then return input.bUseItem end
    if id == INTERUPT_ActivateSpecialEffect then return input.ActiveEffect ~= 0 end
    if id == INTERUPT_InactivateSpecialEffect then return input.InactiveEffect ~= 0 end
    return false
end
function ai:GetSpecialEffectActivateInterruptType(index) return input.ActiveEffect end
function ai:GetSpecialEffectInactivateInterruptType(index) return input.InactiveEffect end
function ai:DbgGetForceActIdx() return 0 end
function ai:DbgGetForceKengekiActIdx() return 0 end
local drawWeights
local originalActive = Common_Battle_Activate
function Common_Battle_Activate(actor, goal, weights, actions, follow, params)
    drawWeights = weights
    return originalActive(actor, goal, weights, actions, follow, params)
end
local originalClash = Common_Kengeki_Activate
function Common_Kengeki_Activate(actor, goal, weights, actions, follow, params)
    drawWeights = weights
    return originalClash(actor, goal, weights, actions, follow, params)
end
function ai:DbgSetLastActIdx(index) HostChosen(false,index,drawWeights) end
function ai:DbgSetLastKengekiActIdx(index) HostChosen(true,index,drawWeights) end

local names = {
    [GOAL_COMMON_ApproachTarget]="ApproachTarget", [GOAL_COMMON_LeaveTarget]="LeaveTarget",
    [GOAL_COMMON_SidewayMove]="SidewayMove", [GOAL_COMMON_Turn]="Turn", [GOAL_COMMON_Wait]="Wait",
    [GOAL_COMMON_AttackTunableSpin]="AttackTunableSpin", [GOAL_COMMON_ComboAttackTunableSpin]="ComboAttackTunableSpin",
    [GOAL_COMMON_ComboRepeat]="ComboRepeat", [GOAL_COMMON_ComboFinal]="ComboFinal",
    [GOAL_COMMON_EndureAttack]="EndureAttack", [GOAL_COMMON_SpinStep]="SpinStep"
}
function queue:ClearSubGoal() HostAdd("Clear",{}) end
function ai:Replanning() HostAdd("Replan",{}) end
local function timingTimer(self,index,value,timing)
    HostWrite(self.index,true,index,value,timing)
    return self
end
local function timingNumber(self,index,value,timing)
    HostWrite(self.index,false,index,value,timing)
    return self
end
function queue:AddSubGoal(id,...)
    local index = HostAdd(names[id],arg)
    return {index=index, TimingSetTimer=timingTimer, TimingSetNumber=timingNumber}
end
function BridgeRun(snapshot, interrupt)
    input = snapshot
    if interrupt then return Goal:Interrupt(ai, queue) end
    return Goal:Activate(ai, queue)
end
function BridgeWrite(timer,slot,value,now)
    if timer then timers[slot] = now + value else numbers[slot] = value end
end
function BridgePlayed(action,now) lastActions[action] = now end
UPDATE_SUCCESS = AI_TIMING_SET__UPDATE_SUCCESS
