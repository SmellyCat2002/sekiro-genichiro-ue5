# 只狼 · 狼资源包

资源来自本机 `D:/steam/steamapps/common/Sekiro`，已转换为 UE 5.8 原生资源，导入当前 MyAsset 项目的 `/Game/Sekiro`。原游戏文件保持原样。

## 从这里开始

在 UE 内容浏览器中打开 `Sekiro/Showcase/L_Sekiro_Showcase`。关卡包含狼的待机、楔丸攻击、战技动作示例，以及武器和特效示例。选择人物后，可在 Skeletal Mesh Component 的 Animation 设置中切换动作；进入模拟可播放。

主模型是 `Wolf/SK_Wolf`，配套骨架是 `Wolf/SK_Wolf_Skeleton`，角色参考姿势身高约 181.3 厘米。模型朝向为 UE 的 +Y；用于默认朝 +X 的 Character 时，可将 Mesh 相对偏航设为 -90°。

## 已导入内容

| 文件夹 | 内容 |
| --- | --- |
| `Wolf` | 狼完整蒙皮模型、原命名骨骼、手部及刀刃挂点 |
| `Animations` | 1,434 段原始动作，统一使用狼骨架，30 fps；保留原始动作编号和根运动 |
| `Weapons/Static` | 58 个武器、刀鞘和忍义手相关组件的静态网格 |
| `Weapons/Rigged` | 同一组 58 个组件的骨骼网格及各自骨架 |
| `Materials`、`Textures` | 99 个模型材质、166 张模型贴图，已绑定到模型 |
| `Audio` | 主共用音效库的 1,418 个 SoundWave，包含战斗相关音效；名称保留原音频编号 |
| `FX/Niagara` | 206 个 UE Niagara 粒子系统 |
| `FX/Trails` | 136 个供动画轨迹通知使用的刀光/拖尾 ParticleSystem |
| `FX/Textures`、`FX/Materials`、`FX/Meshes` | 85 张特效贴图、91 个特效材质、15 个特效静态网格 |

Niagara 和拖尾合计对应 246 条原始 FXR；同一 FXR 可能同时生成粒子与拖尾资源，因此两类数量不能作为独立原效果数量相加。

## 动作、武器和刀光

`A_a000_000000` 可用于待机预览；`A_a050_300000` 是一个楔丸攻击动作；`A_a100_316000` 可用于战技动作预览。所有动作保留源文件编号，不以猜测名称替换。

将静态武器 `Weapons/Static/SM_WP_A_0300` 附着到狼的 `KusabimaruGrip` socket，位置、旋转、缩放选择 Snap to Target。左手挂点为 `ProstheticGrip`。`SM_WP_A_0300_1` 为对应刀鞘组件。

`KusabimaruGrip` 挂在 `R_Weapon` 骨骼，局部位置与旋转均为零；不要再额外应用 Blender 骨骼显示轴的旋转补偿，否则会把正握翻成反握。刀光端点已按同一武器坐标更新。

刀光使用 UE 的 **Anim Notify State → Trail**，设置粒子模板为 `FX/Trails/P_AnimTrail_FXR_…`，两个 socket 分别填 `KusabimaruBladeBase` 和 `KusabimaruBladeTip`。`Showcase/A_Demo_Kusabimaru_Attack` 已设置一个示范通知。此示范将原攻击动作与重建刀光组合，用于展示 UE 连接方法，不代表原游戏该招式的精确效果绑定。

Niagara 资源可以拖入关卡，或通过 Spawn System Attached / Spawn System at Location 播放。SoundWave 可直接在内容浏览器试听，也可用于动画 Sound Notify。原音效事件可能包含随机变体，未将未经确认的事件编号自动绑定成声音通知。

## 转换范围

模型和动作已转换为 UE 可编辑资源。材质和 FXR 特效根据原贴图及参数近似重建，尚未逐项复制原游戏专用着色器、扭曲/模糊后处理、动态灯光、完整网格粒子行为及布料物理。原始动作状态机、攻击判定和可操控角色蓝图不包含在资源包内。

UE 动作数据已经完成米到厘米的位移修正，主模型的根骨骼缩放已归一化。源动画 FBX 再次直接导入 UE 后，需要执行同样的单位转换步骤；不要对现有已修正动作重复乘以 100。

## 源文件和查找依据

同目录 `asset_index.json` 提供动作、武器、声音和特效的 UE 路径、源编号及转换状态索引。

解包文件、转换脚本及中间资产保存于 `E:/Reverse Assets/Sekiro`：

- `export/fbx/SK_Wolf_UE.fbx`：供 UE 使用的厘米制主模型。
- `export/fbx/A_*.fbx`：源编号动作；`export/fbx/` 中另有武器 FBX。
- `export/Wolf.blend`：已装配并绑定材质的 Blender 主模型。
- `export/audio_manifest.json`：UE 音效名称与原 FSB 流名的对应关系。
- `export/events/animation_events.json`：2,209 条 TAE 动作事件记录，含效果、音效及判定时间信息。
- `export/fx/json/`、`export/fx/source_xml/`：280 条已解码 FXR 的原始参数。
- `export/fx/ue_effect_specs.json`：每条效果的已转换图层和未支持类型记录。
- `logs/ue_delivery_validation.json`：目标 UE 项目的最终加载与引用检查结果。

导入资源使用 UE 自带类型。生成特效用的 SekiroAssetTools 是转换工具，使用资源时无需安装。
