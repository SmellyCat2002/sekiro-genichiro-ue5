# 弦一郎资源（UE 5.8）

已导入 `E:/UNREAL/ue projects/MyAsset/Content/Sekiro/Genichiro`。在 UE 内容浏览器中打开 `/Game/Sekiro/Genichiro/Showcase/L_Genichiro_Showcase`，可查看穿甲、巴之雷和持不死斩三套展示角色。资源使用 UE 原生类型，不需要提取时使用的 SekiroAssetTools 转换插件。

建议从以下网格开始；这些版本已处理同一源模型中刀、箭等部件的显隐：

| 用途 | UE 资源路径 |
| --- | --- |
| 穿甲弦一郎 | `/Game/Sekiro/Genichiro/Characters/c7100/SK_Genichiro_Armored` |
| 巴之雷弦一郎 | `/Game/Sekiro/Genichiro/Characters/c7110/SK_Genichiro_Tomoe` |
| 持不死斩版本 | `/Game/Sekiro/Genichiro/Characters/c7110/SK_Genichiro_MortalBlade` |

`SK_c7100`、`SK_c7110` 保留完整源模型；其中同时包含多种武器，直接显示可能发生重叠。`SK_c7101`、`SK_c7111` 是另外保留的过场模型，`SK_c7102` 是脱落铠甲。带 `_Body` 后缀的四个网格已拆出武器，适合自行组装。

已导入 **283 段原始动作**：`Animations/c7100` 有 153 段，`Animations/c7110` 有 130 段。其中 121 段带原始攻击事件（分别为 64、57 段）。动作名保留源 ID，例如 `A_c7100_a000_003000`。穿甲版本使用 c7100 骨架，巴之雷与不死斩版本使用 c7110 骨架；过场模型有不同骨架，没有对应的独立源动画包，使用战斗动作前需要重定向。

`attack_catalog.json` 可按 `kind: attack` 筛选攻击动作，包含动作资源路径、原始攻击窗口、声音 ID、可匹配的音频资源和特效时间。它保留事件信息，不会自动建立伤害判定。全部原始 TAE 事件位于 `E:/Reverse Assets/Sekiro/Genichiro/export/events/animation_events.json`。

`Showcase` 另有三个示例动画，不计入上述 283 段：`A_Demo_c7100_Attack_Sound` 和 `A_Demo_c7110_Attack_Sound` 添加了 Play Sound 通知；`A_Demo_c7110_MortalBlade_FX` 添加了 Niagara 和 AnimTrail 通知。示例采用原始事件时间，声音从文件名匹配候选中选取一条，未重建原游戏的随机变体、混音与条件路由。

`Audio` 有 **226 段去重后的非空 SoundWave**，取自 c7100、c7110 音效包，包含战斗音效与角色发声。两个包中的相同 PCM 数据共用一个 UE 资源；完整映射在 `asset_index.json` 及导出目录的 `audio_manifest.json` 中。此批次未提取全部剧情对白语音包；通用音效仍可使用此前导入的 `/Game/Sekiro/Audio`。

`Weapons/Rigged` 和 `Weapons/Static` 各有 **14 个武器部件组合**，含不同角色及过场变体的刀、不死斩、弓箭。数量包含变体，并非 14 种不同武器。Rigged 版本保留所属角色骨架，可与对应 Body 网格使用 Leader Pose。Static 版本保留源坐标，没有统一到握柄原点，装配时需要自行调整挂接偏移。角色网格已保留原始 Dummy 挂点，命名为 `Dummy_<ID>_<序号>`，`Dummy_<ID>` 指向该 ID 的首个挂点；战斗版本另有 `BladeBase`、`BladeTip` 供刀光使用。

`FX/Niagara` 有 **20 个 Niagara System**，`FX/Trails` 有 **17 个原生 AnimTrail Particle System**，合计覆盖 25 个源 FXR ID；配套有 37 张特效贴图。刀光通过 AnimNotifyState_Trail 的两个刀刃挂点驱动。33 个被引用 FXR 都已保留原始文件和解析数据，另外 8 个尚未转换为 UE 效果，清单见 `asset_index.json`。

本批原生包合计 **797 个，约 679 MiB**：26 个 SkeletalMesh、5 个 Skeleton、14 个 StaticMesh、286 个 AnimSequence（含 3 个示例）、226 个 SoundWave、95 个 Material、107 个 Texture2D、20 个 NiagaraSystem、17 个 ParticleSystem 和 1 个展示关卡。

模型和已导入动作已统一到 UE 厘米单位，顶层 `UE_Root` 的缩放为 1；不要再对现有资产整体乘以 100。导出目录中的模型 FBX 为厘米版本，动作 FBX 保留源单位，重新导入动作时需执行同目录脚本中的平移轨道单位转换。原始 Root 骨骼仍保留在 UE_Root 下。

材质及特效是基于原始贴图、颜色、粒子曲线和事件的 UE 近似实现，未完全复现原游戏的专用毛发、皮肤、扭曲和后处理着色器。布料与头发的游戏物理、Boss AI、受击/伤害逻辑和完整音效混音器未迁移；这些属于后续角色玩法整合。展示图是实际 UE 渲染。

另已提取弦一郎的原始 AI 字节码、反编译 Lua、HavokScript 和行为文件，见 [AI 代码与中文解析](AI_Source/README.zh-CN.md)。该目录用于阅读和后续移植，尚未建立 UE 行为树。

独立加载校验已通过：797 个包全部可加载，283 段原始动作时长误差为 0；269 个材质槽、1,381 个挂点和 238 个依赖引用检查通过，无缺失引用，且未加载转换插件。

可再次加工的 FBX、Blender 文件、贴图、WAV、源事件和 FXR 数据位于 `E:/Reverse Assets/Sekiro/Genichiro/export`；处理脚本及验证记录位于相邻的 `scripts`、`logs`。最终独立加载检查记录为 `logs/ue_delivery_validation.json`，逐文件交付哈希为 `logs/delivery_files.json`。
