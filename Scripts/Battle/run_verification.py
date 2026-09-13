"""Run the battle's isolated Unreal runtime fixtures and normal-input duel.

Use --mode contracts --fps 30 for one scenario. With no arguments this runs
contracts at 30/60/120 fps, AI situations, restart, and an input-driven duel.
The generated fixture worlds are temporary; saved gameplay assets are not edited.
"""
import argparse,json,subprocess,sys
from pathlib import Path

p=argparse.ArgumentParser()
p.add_argument('--engine',default='D:/Unreal5.8/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe')
p.add_argument('--mode',choices=['contracts','ai','restart','duel'])
p.add_argument('--fps',type=int,default=60)
args=p.parse_args()
project=Path(__file__).resolve().parents[2]
out=project/'Saved/Battle';out.mkdir(parents=True,exist_ok=True)
jobs=[(args.mode,args.fps)] if args.mode else [('contracts',30),('contracts',60),('contracts',120),('ai',60),('restart',60),('duel',60)]
failed=[]
for mode,fps in jobs:
    log=out/f'{mode}_{fps}.log'
    report=out/f'verify_{mode}_{fps}.json'
    # The report is the authority; Unreal shutdown can replace a process exit code.
    if report.exists(): report.unlink()
    cmd=[args.engine,str(project/'MyAsset.uproject'),'/Game/Sekiro/Battle/L_Genichiro_Battle',
        '-game','-NullRHI','-unattended','-nosound','-nosplash',f'-BattleVerify={mode}',f'-BattleFPS={fps}',f'-abslog={log}','-stdout']
    with (out/f'{mode}_{fps}.stdout.log').open('w',encoding='utf-8') as stream:
        result=subprocess.run(cmd,stdout=stream,stderr=subprocess.STDOUT,timeout=240)
    data=json.loads(report.read_text(encoding='utf-8-sig')) if report.exists() else {'failures':1,'checks':['Missing completed report']}
    print(f'{mode} {fps} fps: {data["failures"]} failures')
    if data['failures']:
        failed.append(f'{mode}_{fps}')
        print('\n'.join(x for x in data['checks'] if x.startswith('FAIL') or x.startswith('Missing')))
sys.exit(bool(failed))
