# 狼对战弦一郎 · UE5

使用 Unreal Engine 5.8.2 制作的本地单人战斗工程。操控狼，完成弦一郎两条穿甲生命与巴之雷阶段的三次忍杀。

包含连击、蓄力突刺、格挡与弹反、看破、跳跃与踩踏、雷返、葫芦治疗，以及死亡、一次复活、暂停和重新挑战。战斗逻辑使用 C++，角色、动画和数值通过蓝图及数据资产配置。场地为简洁道场，不是完整原版场景，也不宣称逐帧复刻原版。

## 下载与打开

需要 **UE 5.8.2、Git LFS，以及 Visual Studio C++ 游戏开发工具和 Windows SDK**。仓库提供源码，不包含编译好的游戏模块。

```sh
git lfs install
git clone https://github.com/volieteven-end/sekiro-genichiro-ue5.git
cd sekiro-genichiro-ue5
git lfs pull
```

素材由 Git LFS 管理，完整内容约 3.05 GB。建议使用上述命令克隆；普通源码 ZIP 可能只包含大文件指针。

1. 右键 `MyAsset.uproject`，生成 Visual Studio 工程文件。
2. 打开生成的解决方案，以 `Development Editor / Win64` 编译 `MyAsset`。
3. 打开 `MyAsset.uproject`，进入 `/Game/Sekiro/Battle/L_Genichiro_Battle`，点击 **Play**。

首次编译和着色器准备需要等待；编译缓存会增加本地磁盘占用。

## 操作

| 输入 | 行为 |
| --- | --- |
| WASD / 鼠标 | 移动 / 镜头 |
| 鼠标中键 | 锁定 / 解除锁定 |
| 左键 / 长按 | 普攻、忍杀 / 蓄力突刺；空中接雷后左键雷返 |
| 右键 | 格挡 / 及时按下弹反 |
| Shift / 长按 | 垫步、迎向突刺看破 / 奔跑 |
| Space | 跳跃；空中近身再次按下踩踏 |
| R | 伤药葫芦 |
| Esc / Shift+Esc | 暂停菜单 / 结束编辑器 Play |

## 工程内容

- `Source/`：战斗逻辑、AI、UI、编辑器生成工具和验证代码。
- `Content/`：角色、动画、声音、特效、蓝图、数据资产与关卡。
- `Scripts/Battle/`：动作清单、资产生成与测试脚本；部分生成脚本引用素材提取目录，使用前需按本机环境调整路径。

详细操作、参数入口和验证方式见 [README_Battle.md](README_Battle.md)。编译产物、缓存、日志和自动保存未纳入仓库。

## 素材说明

本工程使用《只狼》相关角色、动画、声音和第三方素材。相关作品、商标及素材权利归各自权利人；仓库未对这些素材另行授予使用许可。
