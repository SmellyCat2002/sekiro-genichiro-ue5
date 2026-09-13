import json
from pathlib import Path
import unreal

project=Path(unreal.Paths.project_dir())
success=unreal.BattleAssetBuilder.build_battle_assets(str(project/'Scripts/Battle/battle_manifest.json'))
report=json.loads(unreal.BattleAssetBuilder.validate_battle_assets())
report['build_success']=success
(project/'Saved/Battle/asset_validation.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
unreal.log('BATTLE_ASSET_VALIDATION '+json.dumps(report))
if not success or report['errors']:
    raise RuntimeError('Battle asset build/validation failed; see Saved/Battle reports')
