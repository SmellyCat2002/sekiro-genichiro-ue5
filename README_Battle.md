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

## 弦一郎的出招决策

穿甲阶段执行仓库里的原始 Lua 5.0 字节码 `710000_battle`，巴之雷执行 `711000_battle`。每个角色独立保存计数器、观察的特效、动作历史和计时器。主动计划会先询问交锋。弹反时机、中弹、道具和特效变化走中断回调。蓝图的 `GetEligiblePatterns` 可查看上一次抽选时真正使用的候选和最终权重。

脚本给出动作号及子目标，UE 负责接近、转向、侧移、碰撞和播放。穿甲使用苇名城 NPC 参数 71001000，巴之雷使用 71100000。角色数据里的体干条表示累积的体干伤害，AI 读取的是剩余体干。动画判定窗来自 TAE。比如穿甲的 3101、3102、3103 共用 3100 的骨骼动作，各自保留防守事件。3092 的动作和事件按原表导入 8603。

命中类型和「危」提示也从对应事件读取。例如巴之雷的 3039 会发射雷箭，3042 和 3043 的「危」分别在第 25 和第 35 帧出现。含看破探针的突刺按同一有效窗口结算一次。

脚本抽选使用 UE 的随机数流，同一输入可能抽中不同的合法动作。移动、碰撞体、伤害、投技配对和部分原生事件仍由 UE 战斗系统实现。原脚本可请求后撤步 5211，目前的弦一郎资源里没有可确认的动画绑定；遇到这个子目标时会记录动作号，并在下一次决策时重新选招。整场战斗的逐帧一致性还需原作与 UE 同场景录像比对。

## 编辑入口

- `Content/Sekiro/Battle/Data/DA_Wolf`、`DA_Armored`、`DA_Tomoe` 提供生命、躯干、招式、位移、音效和特效。弦一郎的选择权重由角色脚本在运行时给出。
- `Content/Sekiro/Battle/Blueprints`：角色、控制器和 GameMode 蓝图。
- `Content/Sekiro/Battle/AnimationBlueprints`、`Montages`：移动混合空间、上身防御及动作 Montage。
- `Content/Sekiro/Battle/UI/WBP_BattleHUD`：HUD 蓝图入口；布局与菜单行为在 `Source/SekiroBattle/Private/BattleHUDWidget.cpp`，颜色可在蓝图默认值调整。
- `Source/SekiroBattle`：战斗判定、CharacterMovement、Enhanced Input、AI、投射物与阶段循环。
- `Scripts/Battle/battle_manifest.json`：可重建的动作清单，记录原动画路径和事件时间。

原素材与展示关卡保留。狼原网格的参考根骨为单位缩放，但原 Skeleton 的参考根骨为 100 倍；战斗使用独立骨架、网格和动画副本修正该不一致，避免 UE 把根运动放大 100 倍。未对厘米制动作再次整体缩放。

## 重建与验证

先用 `Build.bat MyAssetEditor Win64 Development -Project=".../MyAsset.uproject"` 编译。需要重建生成资产时，运行 `Scripts/Battle/create_manifest.py`，再用 Unreal 的 Python commandlet 执行 `Scripts/Battle/build_assets.py`。重建会覆盖 `Sekiro/Battle` 下的生成资产，因此直接在编辑器调整的数值应同步到动作清单。

运行 `python Scripts/Battle/run_verification.py` 检查 30/60/120 fps 判定与位移、AI 场景、重开以及正常输入的三阶段对战。测试报告在 `Saved/Battle/verify_*.json`，交锋记录在同名 `.events.txt`。规则自动测试名为 `Sekiro.Battle`。

用 `python Scripts/Battle/verify_genichiro_scripts.py --lua <Lua5.0可执行文件>` 可重放城楼两种形态各 32 个输入场景，与 `decision_comparison.json` 的原版记录逐项比较候选权重或动作输出。运行时加载的两个角色和五个共通字节码已与本地游戏解包逐字节核对。要重新生成动作表，运行 `python Scripts/Battle/build_genichiro_move_table.py <c7100.tae> <c7110.tae> <参数CSV目录>`。使用 `python Scripts/Battle/build_genichiro_event_table.py <TAE事件CSV目录> <参数CSV目录> --check` 可独立核验状态窗口与受击反应表。

运行夹具的生命、位置等设置仅用于其临时测试世界。`duel` 场景通过同一键鼠输入路径操作，保留正常 AI、伤害、生命、补给和忍杀推进规则；它与受控的阶段规则检查分开记录。

需要观察自动对战画面时，用 `UnrealEditor.exe ".../MyAsset.uproject" /Game/Sekiro/Battle/L_Genichiro_Battle -game -windowed -BattleVerify=duel -BattleFPS=60 -BattleVisual` 启动。结束后保留胜利画面供检查，关闭游戏窗口即可退出。普通编辑器 Play 不会启用自动操作。

早期使用预设招式队列的版本曾用正常输入完成三次忍杀，记录 10 次弹反和 1 次雷返。重新验收脚本驱动版时，请运行 `Sekiro.Battle.GenichiroScript`（实际字节码的距离、交锋与变招）、`Sekiro.Battle.Genichiro.SourceMoves`（原动作与事件引用），再运行上述工程内的 AI 和三阶段对战。自动玩家可精确读取攻击窗口，通关记录衡量的是流程可执行性。

当前范围为本地单人 UE 试玩、简洁道场和可调战斗参数，不包含完整天守阁建筑、剧情过场、忍义手、技能树、联机或独立打包，也不宣称逐帧复刻原版。
