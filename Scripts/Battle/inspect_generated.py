import unreal,json
from pathlib import Path
rows=[]
for path in ['/Game/Sekiro/Animations/A_a050_300020','/Game/Sekiro/Battle/Animations/Wolf/A_Wolf_Slash1','/Game/Sekiro/Battle/Montages/Wolf/AM_Wolf_Slash1','/Game/Sekiro/Battle/Animations/Armored/A_Armored_DoubleCut']:
    a=unreal.load_asset(path)
    row=dict(path=path,cls=a.get_class().get_name(),length=a.get_play_length(),rate=a.get_editor_property('rate_scale'))
    if isinstance(a,unreal.AnimSequence):
        row.update(root=a.get_editor_property('enable_root_motion'),additive=str(a.get_editor_property('additive_anim_type')))
        row['samples']=[]
        for t in [0,.2,.4,.6,1.2]:
            opt=unreal.AnimPoseEvaluationOptions();opt.set_editor_property('extract_root_motion',False);opt.set_editor_property('incorporate_root_motion_into_pose',True)
            pose=unreal.AnimPoseExtensions.get_anim_pose_at_time(a,t,opt)
            tr=unreal.AnimPoseExtensions.get_bone_pose(pose,'Root' if 'Wolf' in path or '/Animations/A_' in path else 'UE_Root',unreal.AnimPoseSpaces.WORLD)
            row['samples'].append([t,list(tr.translation.to_tuple())])
    rows.append(row)
Path(unreal.Paths.project_saved_dir(),'Battle/generated_probe.json').write_text(json.dumps(rows,indent=2))
