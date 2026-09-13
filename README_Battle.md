# 狼对战弦一郎

使用 UE 5.8 打开 `MyAsset.uproject`，默认进入 `/Game/Sekiro/Battle/L_Genichiro_Battle`，点击 Play 后操控狼。目标是完成两条穿甲生命及巴之雷阶段的三次忍杀。

## 操作

| 输入 | 行为 |
| --- | --- |
| WASD / 鼠标 | 移动 / 自由镜头 |
| 鼠标中键 | 锁定或解除锁定 |
| 左键 / 长按左键 | 普攻连段 / 蓄力突刺；近身忍杀机会时执行忍杀 |
| 右键 | 及时按下弹反；持续按住格挡 |
| Shift | 点击垫步，按住奔跑；迎向突刺垫步可看破 |
| Space | 跳跃；空中近身再次按下踩踏 |
| R | 伤药葫芦 |
| 空中接雷后左键 | 落地前雷返 |
| Esc | 暂停、继续或重新挑战 |
| Shift+Esc | 结束编辑器 Play |

每场五次葫芦、一次半血复活。阶段间保留狼的生命与补给，重开恢复初始资源。Boss 生命归零或躯干崩溃时，需要靠近按左键忍杀。

## 编辑入口

- `Content/Sekiro/Battle/Data/DA_Wolf`、`DA_Armored`、`DA_Tomoe`：生命、躯干、招式、判定窗口、位移、音效、特效和加权招式队列。
- `Content/Sekiro/Battle/Blueprints`：角色、控制器和 GameMode 蓝图。
- `Content/Sekiro/Battle/AnimationBlueprints`、`Montages`：移动混合空间、上身防御及动作 Montage。
- `Content/Sekiro/Battle/UI/WBP_BattleHUD`：HUD 蓝图入口；布局与菜单行为在 `Source/SekiroBattle/Private/BattleHUDWidget.cpp`，颜色可在蓝图默认值调整。
- `Source/SekiroBattle`：战斗判定、CharacterMovement、Enhanced Input、AI、投射物与阶段循环。
- `Scripts/Battle/battle_manifest.json`：可重建的动作清单，记录原动画路径和事件时间。

原素材与展示关卡保留。狼原网格的参考根骨为单位缩放，但原 Skeleton 的参考根骨为 100 倍；战斗使用独立骨架、网格和动画副本修正该不一致，避免 UE 把根运动放大 100 倍。未对厘米制动作再次整体缩放。

## 重建与验证

先用 `Build.bat MyAssetEditor Win64 Development -Project=".../MyAsset.uproject"` 编译。需要重建生成资产时，运行 `Scripts/Battle/create_manifest.py`，再用 Unreal 的 Python commandlet 执行 `Scripts/Battle/build_assets.py`。重建会覆盖 `Sekiro/Battle` 下的生成资产，因此直接在编辑器调整的数值应同步到动作清单。

运行 `python Scripts/Battle/run_verification.py` 检查 30/60/120 fps 判定与位移、AI 场景、重开以及正常输入的三阶段对战。测试报告在 `Saved/Battle/verify_*.json`，交锋记录在同名 `.events.txt`。规则自动测试名为 `Sekiro.Battle`。

运行夹具的生命、位置等设置仅用于其临时测试世界。`duel` 场景通过同一键鼠输入路径操作，保留正常 AI、伤害、生命、补给和忍杀推进规则；它与受控的阶段规则检查分开记录。

需要观察自动对战画面时，用 `UnrealEditor.exe ".../MyAsset.uproject" /Game/Sekiro/Battle/L_Genichiro_Battle -game -windowed -BattleVerify=duel -BattleFPS=60 -BattleVisual` 启动。结束后保留胜利画面供检查，关闭游戏窗口即可退出。普通编辑器 Play 不会启用自动操作。

本次验证通过 C++／蓝图构建和资产检查、30／60／120 fps 核心规则、AI 场景及重开检查。有画面的正常输入自动对战完成三次忍杀，记录 10 次弹反和 1 次雷返；编辑器中另外操作验证了死亡、复活、暂停、重开及 Shift+Esc 结束 Play。自动对战具有精确输入时机，其完成时间不代表普通玩家的通关难度。

当前范围为本地单人 UE 试玩、简洁道场和可调战斗参数，不包含完整天守阁建筑、剧情过场、忍义手、技能树、联机或独立打包，也不宣称逐帧复刻原版。
