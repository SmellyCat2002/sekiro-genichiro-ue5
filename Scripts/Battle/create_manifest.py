"""Curated battle moves. Timing is source TAE time; balance/cancels are gameplay values.

Only AttackBehavior produces sword windows. BulletBehavior IDs 500..599 are
projectiles; 980+ are danger markers and must never become damaging arrows.
Run with local Python, then build_assets.py inside Unreal Editor.
"""
import json
from pathlib import Path

PROJECT = Path(__file__).resolve().parents[2]
SOURCE = Path('E:/Reverse Assets/Sekiro')
INDEX = json.loads((PROJECT/'Content/Sekiro/asset_index.json').read_text())
PROBE = json.loads((PROJECT/'Saved/Battle/source_probe.json').read_text())
DURATIONS = {x['asset'].split('.')[0]: x['duration'] for x in PROBE}
DURATIONS.update({x['asset']: x['duration_seconds'] for x in INDEX['animations']})
W_EVENTS = json.loads((SOURCE/'export/events/animation_events.json').read_text())
G_EVENTS = json.loads((SOURCE/'Genichiro/export/events/animation_events.json').read_text())
AUDIO = {x['asset'].split('/')[-1]: x['asset'] for x in INDEX['audio']}

def w(code): return '/Game/Sekiro/Animations/A_'+code
def g(role, number):
    c='c7110' if role=='Tomoe' else 'c7100'
    return f'/Game/Sekiro/Genichiro/Animations/{c}/A_{c}_a000_{number:06d}'

def events(asset):
    name=asset.split('/')[-1]
    if name.startswith('A_c'):
        c=name.split('_')[1]; file='_'.join(name.split('_')[2:])+'.hkt'
        rows=[x for x in G_EVENTS if x['tae']==c and x['AnimFileName']==file]
    else:
        file=name[2:]+'.hkt';rows=[x for x in W_EVENTS if x['AnimFileName']==file]
    return rows[0]['events'] if rows else []

def move(id, asset, **kw):
    assert asset in DURATIONS, asset
    start=kw.get('source_start',0)
    end=min(kw.get('source_end',DURATIONS[asset]),DURATIONS[asset])
    # One attack can reference several equipment/status variants at the same time.
    windows=sorted(set((round(e['StartTime']-start,6),round(e['EndTime']-start,6))
        for e in events(asset) if e['label']=='AttackBehavior'
        and e['StartTime']>=start and e['EndTime']<=end+.002))
    windows=[dict(start=a,end=b) for a,b in windows]
    projectiles=sorted(set(round(e['StartTime']-start,6) for e in events(asset)
        if e['label']=='BulletBehavior' and 500<=e['parameters'].get('BehaviorJudgeID',0)<600
        and start<=e['StartTime']<end))
    result=dict(id=id,source=asset,source_end=end,root_motion=True,root_scale=.48,
        damage=22,posture=19,rate=1,windows=windows,projectiles=projectiles,
        timing_source='Extracted TAE AttackBehavior; deduplicated time ranges',
        cues=[dict(time=max(0,x['start']-.1),sound=AUDIO['S_swing-katana']) for x in windows])
    result.update(kw)
    if result.get('state','Attacking')!='Attacking':
        result.update(windows=[],projectiles=[],cues=kw.get('cues',[]))
    last=max([x['end'] for x in result['windows']]+result['projectiles']+[0])
    result.setdefault('cancel_at',min(end-start,max(last+.24,.5)))
    result.setdefault('buffer_at',max(0,result['cancel_at']-.2))
    assert all(0<=x['start']<x['end']<=end-start+.002 for x in result['windows']), id
    return result

def passive(id,asset,state='Staggered',**kw):
    return move(id,asset,state=state,root_motion=False,**kw)

def common(role, mesh):
    return dict(id=role,mesh=mesh,mesh_z=-92,speed=380,sprint_speed=680,
        health=100,posture=100,recovery=13,
        deflect_sound=AUDIO['S_sword-x-sword1'],hit_sound=AUDIO['S_enemy_damage1'],
        perilous_sound=AUDIO['S_charge-comboattack'],
        clash_effect='/Game/Sekiro/Genichiro/FX/Niagara/NS_FXR_000030300',
        lightning_effect='/Game/Sekiro/Genichiro/FX/Niagara/NS_FXR_000671026',
        trail='/Game/Sekiro/FX/Trails/P_AnimTrail_FXR_000034002')

wolf=common('Wolf','/Game/Sekiro/Wolf/SK_Wolf')
wolf.update(display_name='狼',blade_base='KusabimaruBladeBase',blade_tip='KusabimaruBladeTip',
    sword='/Game/Sekiro/Weapons/Static/SM_WP_A_0300',guard=w('a050_002000'))
wolf['locomotion']=[dict(source=w('a000_000000'),right=0,forward=0)]
for prefix,speed in [('0002',180),('0005',680)]:
    for suffix,right,forward in [('00',0,speed),('01',0,-speed),('02',-speed,0),('03',speed,0)]:
        wolf['locomotion'].append(dict(source=w('a000_'+prefix+suffix),right=right,forward=forward))
wolf['moves']=[
    move('Slash1',w('a050_300020'),damage=16,posture=19,rate=1.2,root_scale=.4,cancel_at=.72,buffer_at=.47),
    move('Slash2',w('a050_300030'),damage=17,posture=20,rate=1.2,root_scale=.4,cancel_at=.65,buffer_at=.4),
    move('Slash3',w('a050_300040'),damage=20,posture=23,rate=1.2,root_scale=.4,cancel_at=.75,buffer_at=.5),
    move('Thrust',w('a050_301000'),attack='Thrust',damage=27,posture=27,rate=1.3,root_scale=.35,cancel_at=1.08),
    passive('Jump',w('a000_201110'),state='Free',source_end=1.1),
    passive('Heal',w('a000_250000'),state='Healing',effect_at=.7,cues=[dict(time=.7,sound=AUDIO['S_EST-drink'])]),
    passive('Hit',w('a000_100100')),
    passive('HitHeavy',w('a000_100200')),
    passive('GuardBreak',w('a000_100200'),hold_pose=True),
    passive('Death',w('a000_100801'),state='Dead',hold_pose=True),
    passive('Revive',w('a000_100321'),state='Healing'),
    passive('Execute',w('a200_510000'),state='Paired',source_end=2.3),
    passive('Mikiri',w('a200_511300'),state='Paired',source_end=.85),
    move('LightningReturn',w('a050_300110'),attack='Lightning',root_motion=False,
         windows=[],projectiles=[.16],damage=135,posture=95,rate=1.5,source_end=.85,
         cues=[dict(time=.04,effect=wolf['lightning_effect'],socket='R_Weapon')]),
]
for direction,number in [('Forward',213301),('Back',213302),('Left',213303),('Right',213304)]:
    wolf['moves'].append(move('Dodge'+direction,w(f'a000_{number:06d}'),state='Dodging',
        root_scale=.45,rate=1.6,source_end=1.2,invulnerable_start=0,invulnerable_end=.32))

characters=[wolf]
for role in ['Armored','Tomoe']:
    char='c7110' if role=='Tomoe' else 'c7100'
    model='Tomoe' if role=='Tomoe' else 'Armored'
    boss=common(role,f'/Game/Sekiro/Genichiro/Characters/{char}/SK_Genichiro_{model}')
    boss.update(display_name='巴之雷 · 弦一郎' if role=='Tomoe' else '苇名弦一郎',
        health=540 if role=='Tomoe' else 600,posture=220 if role=='Tomoe' else 240,
        recovery=17,speed=320,sprint_speed=560,blade_base='BladeBase',blade_tip='BladeTip',
        guard=g(role,400000 if role=='Tomoe' else 500000))
    boss['locomotion']=[dict(source=g(role,400000),right=0,forward=0)]
    for num,r,f in [(405000,0,160),(405001,0,-160),(405002,-160,0),(405003,160,0),
                    (405010,0,560),(405001,0,-560),(405002,-560,0),(405003,560,0)]:
        boss['locomotion'].append(dict(source=g(role,num),right=r,forward=f))
    moves=[]
    for id,num in [('Cut1',3000),('Cut2',3001),('Cut3',3002),('Cut4',3003),('DoubleCut',3004),
        ('JumpCut',3005),('ShortFlurry',3010),('Bow',3014),('BowFollow',3015),('RunningCut',3016),
        ('JumpBow',3018),('Thrust',3025),('Sweep',3021),('MedicinePunish',3023),
        ('LowThrust',3025),('Counter',3029),('LongComboStart',3040),('LongComboEnd',3041)]:
        if role=='Tomoe' and num==3020: num=3025
        m=move(id,g(role,num),root_scale=.6,damage=25,posture=26,turn_until=.35)
        if id in ['Thrust','LowThrust']: m.update(attack='Thrust',damage=35,posture=36,interruptible=False)
        if id=='Sweep': m.update(attack='Sweep',damage=32,posture=32,interruptible=False)
        if id in ['Bow','JumpBow','MedicinePunish']: m.update(attack='Arrow',damage=18,posture=18)
        if id in ['JumpCut','RunningCut']: m.update(damage=32,posture=34,interruptible=False)
        if id.startswith('LongCombo'):m.update(damage=17,posture=20,interruptible=False)
        # Source body motion already contains jump arcs: do not add a second launch.
        moves.append(m)
    moves += [passive('Hit',g(role,8010)),passive('HitHeavy',g(role,8130)),
        passive('GuardBreak',g(role,7110),hold_pose=True),
        passive('MikiriVictim',g(role,7620),state='Paired',source_end=.85),
        passive('ExecutionVictim',g(role,8900),state='Paired',source_end=2.3),
        passive('Recover',g(role,7620),state='Transition',source_start=1.2),
        passive('PhaseIntro',g(role,400000),state='Transition',source_end=2.4),
        passive('Death',g(role,7110),state='Dead',hold_pose=True)]
    patterns=[]
    def pat(id,ids,lo,hi,weight,cooldown=3,min_phase=0):
        patterns.append(dict(id=id,moves=ids.split(),min_distance=lo,max_distance=hi,
            weight=weight,cooldown=cooldown,min_phase=min_phase,max_phase=2,
            decision_source=f'{710000 if role=="Armored" else 711000}_battle.lua; gameplay distances in cm'))
    pat('FourCuts','Cut1 Cut2 Cut3 Cut4',0,280,28)
    pat('CutThrust','Cut1 Cut2 ShortFlurry LowThrust',0,280,15,6)
    pat('DoubleCut','DoubleCut',0,300,12)
    pat('LongCombo','LongComboStart LongComboEnd',0,320,12,10)
    pat('BowFollow','Bow BowFollow',250,650,18,4)
    pat('RetreatBow','JumpBow',0,290,8,7)
    pat('JumpThrust','JumpCut Thrust',140,420,16,7)
    pat('JumpSweep','JumpCut Sweep',120,400,18,7,1)
    pat('RunningCut','RunningCut',320,850,25,4)
    pat('Bow','Bow',500,1100,25,4)
    if role=='Tomoe':
        moves.append(move('LeapingThrust',g(role,3008),attack='Thrust',damage=39,posture=38,
            root_scale=.65,interruptible=False,turn_until=.5))
        pat('LeapingThrust','LeapingThrust',270,1000,35,7,2)
        for id,num in [('LightningBow',3039),('LightningSlash',3042),('LightningSweep',3043)]:
            m=move(id,g(role,num),attack='Lightning',damage=48,posture=38,root_scale=.6,interruptible=False)
            m['cues'] += [dict(time=max(0,(m['projectiles'] or [m['windows'][0]['start']])[0]-.6),
                effect=boss['lightning_effect'],socket='R_Weapon')]
            moves.append(m)
            pat(id,id,0 if num!=3039 else 250,650 if num!=3039 else 1100,22,15,2)
    boss.update(moves=moves,patterns=patterns)
    characters.append(boss)

manifest=dict(schema=1,units='centimeters',timing='source animation seconds, divided by rate at runtime',
    original_assets_modified=False,characters=characters)
target=Path(__file__).with_name('battle_manifest.json')
target.write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf-8')
print(f'{target}: {sum(len(c["moves"]) for c in characters)} moves')
