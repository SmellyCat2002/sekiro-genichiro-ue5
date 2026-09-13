"""Read-only UE source-animation sampling for Battle asset selection."""
import json, math, traceback
from pathlib import Path
import unreal

project=Path(unreal.Paths.project_dir())
out=project/'Saved/Battle'; out.mkdir(parents=True,exist_ok=True)
paths=unreal.EditorAssetLibrary.list_assets('/Game/Sekiro/Animations',True,False)
wolf=[]
for path in paths:
    name=path.split('/')[-1].split('.')[0]
    if name.startswith('A_a000_') or name.startswith('A_a050_'):
        wolf.append(path)
geni=unreal.EditorAssetLibrary.list_assets('/Game/Sekiro/Genichiro/Animations',True,False)
report=[]
for i,path in enumerate(wolf+list(geni)):
    try:
        a=unreal.load_asset(path); duration=a.get_play_length()
        options=unreal.AnimPoseEvaluationOptions()
        options.set_editor_property('extract_root_motion',False)
        options.set_editor_property('incorporate_root_motion_into_pose',True)
        poses=[]
        names=None
        for t in [0,duration*.25,duration*.5,duration*.75,max(0,duration-1/30)]:
            pose=unreal.AnimPoseExtensions.get_anim_pose_at_time(a,t,options)
            if names is None:names=[str(n) for n in unreal.AnimPoseExtensions.get_bone_names(pose)]
            points={}
            for bone in ['UE_Root','Root','RootPos','Head','R_Weapon','R_Hand','L_Hand','R_Foot','L_Foot']:
                if bone not in names:continue
                tr=unreal.AnimPoseExtensions.get_bone_pose(pose,bone,unreal.AnimPoseSpaces.WORLD)
                p=tr.translation;q=tr.rotation;s=tr.scale3d
                points[bone]={'p':[round(p.x,3),round(p.y,3),round(p.z,3)],'q':[round(q.x,5),round(q.y,5),round(q.z,5),round(q.w,5)],'s':[s.x,s.y,s.z]}
            poses.append({'t':t,'bones':points})
        report.append({'asset':a.get_path_name(),'duration':duration,'enable_root_motion':a.get_editor_property('enable_root_motion'),'poses':poses})
    except Exception:report.append({'asset':path,'error':traceback.format_exc()})
    if i%50==49:print('SOURCE_PROBE_PROGRESS',i+1,flush=True)
(out/'source_probe.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
print('SOURCE_PROBE_DONE',len(report),'errors',sum('error' in r for r in report),flush=True)
