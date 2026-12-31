# 新增鸟种与修复 SOP

[实拍与造型](#real-references) · [骨架、蒙皮与动作](#rigging) · [羽色贴图制作](#plumage) · [发布与复核](#qa) · [实机验收](FieldTest.zh-CN.md) · [构建与依赖](Development.md)

<a id="current"></a>

## 当前流程

当前生成四鸟合并包。物种顺序和资源键见 `tools/flock.py`，不要重排已有项。三种新鸟分别在 `tools/species/` 实现外形、材质和动作，保留原生关节命名和旋转约定，各自生成独立的绑定骨架。构建器 `tools/species/build_birds.py` 校验落脚、转动连续性和模型回读。四鸟共 36 个绘制文件、4 个骨架、12 个新增纹理键。昼夜地点索引见 `src/runtime/WildSites.h`，生成与习性见 `src/runtime/ResidentSpawn.h` 和 `src/runtime/Flock.h`。地图与菜单分别在 `src/runtime/SpawnMap.h` 和 `src/runtime/DebugMenu.h`。图鉴占第 61–64 项。

### 先保存能判断对错的证据

1. 记录用户的操作顺序、实际现象和正常对照。先看本地资料、成品、日志及现有测试。只在缺少能区分原因的现场信息时向用户补问。实机由用户操作，不启动游戏，不用 Computer Use。
2. 核对 Git 根目录、提交、工作区差异和外置 `Kingfisher-local.json`。核对当前进程、加载器版本及实载副本。源码、上次发布和正在运行的版本可能不同。无运行进程时只给出离线结论。
3. 找最后一次正常的实现并查明当时改了什么。制作贴图直接执行[羽色贴图制作](#plumage)。早期翠鸟读取路径的历史对照见父仓库 `05b887a`、`0cb784b`、`37e063a`，供排错时查阅。
4. 同一问题再次出现，保留前一次说法及反例，写下要排除的原因和预计能看到的差异。先让旧版在失败样本上暴露问题，再在候选版复测。不能离线重现的，列入[实机验收](FieldTest.zh-CN.md)，保留未确认状态。

### 双宿主复核

原生 LMB 0.9.1 使用根目录的 `larp.exe` 和 `larp_runtime.dll`，VISE 1.1.0 也应在该目录。旧 `bin` 目录即使存在 `vise_core.dll` 也不能当作当前宿主。检查 `VISE_GAME_DIR`、`LARP_GAME_DIR` 和启动器的 `larp-game-dir.txt`，只读核对目标池，LMB 不创建 `data/ttdb` 联接。对 VODKA 仍选 `vodka.exe` 所在目录。

VISE 目标映像必须具有 `0x6AF783D4` 时间戳。原版跨度 `0x0B06D000` 和 LMB 转换后的 `0x0B545000` 均可接受，插件只将原版跨度内的地址用作游戏入口。运行 `python -B tests/regression.py`，再对同一候选 ASI 分别运行 `build/kf-runtime/test_plugin.exe $asi` 和 `build/kf-runtime/test_plugin.exe $asi --lmb`。人工构造的 VODKA 槽位从 0 重定位到 23，LMB 使用模拟原生槽位 7，错误时间戳和大小偏差一页的映像必须被拒绝。槽位数值仅适用于测试。两套模拟通过后，仍需分别对实际目录运行 `check-hot`，核对 PID、热切副本、贴图服务、模型和字典记录。

<a id="real-references"></a>

### 新建和返修都先找实拍

**静态必须有同种实拍照片，动态每个动作必须有对应的连续实拍视频。** 开始前先看用户指定的原片和时段，再主动找缺失视角或动作。原生模型、游戏动作、渲染图、AI 图、示意图和鸟类学描述均不能代替实拍。静态站姿不能证明呼吸、吞咽或走停的运动过程。

将可保存的原片放在本地 `build/field-references/`，把模型预览和对比结果与原片分目录保存。按[素材与覆盖记录](MotionReferences.zh-CN.md#coverage)记下来源、物种、角度、时间码、取点和修改结果。近缘种只能辅助解释动作。关键阶段被遮挡、物种不符或没有拍到时，继续找能补全的实拍，标出尚未取证的部分。未覆盖的动作不能按实拍验收通过。

1. **选供体。** 先比较游戏内相近鸟的体型、腿长、颈链、翼尾和动作。分别记录轮廓来源、网格拓扑、骨架与行为来源。能用某骨架播放，只说明兼容性。禁止默认把所有鸟缩放自麻雀。现有三鸟的选择和局限见[造型来源](MotionReferences.zh-CN.md)。
2. **先定静态。** 找同种侧面全身、正面或斜侧照及头部高清特写，羽色参考要能辨别性别、年龄和光照。按拍摄视角摆好模型，统一尺度，叠合轮廓。全身图以喙尾水平距离归一化，量眼心、喙尖、头顶、翼尖、尾尖与足底。局部放大核对眼眶、头喙交界、嘴角与弯钩。眼喙两点对齐的特写只能检查形状，眼喙间距要从全身图独立测量。每轮保存实拍与模型对照，修正后复测再做动作。
3. **逐个动作分析实拍。** 逐帧标出原片的起动、发力、极值、接触、停顿和恢复，记帧率与时间码。按实拍建立姿势和节奏，明确哪部分保持静止。乌鸫用 `wudong.mp4` 对照低头翘尾疾走、停稳抬头，夜鹰用 `yeying.mp4` 的 2–10 秒对照开喙、喉动与后脑稳定，夜鹭静立用 `Volwassen_kwak-4961834.webm` 前 10 秒。其他动作逐项找对应原片。鸟鸣只用有来源、授权及剪辑记录的本种录音。
4. **每版回读比较。** 将解码后的成品与实拍按同角度、同尺度并排原速播放，叠合关键帧。以秒对齐不同帧率，另记动画改速或压缩等待的区间。量脚底滑动、道具与喙尖的间距、身轴和翼尾角度，查看过渡、循环接头和所有 LOD。修正后重新导出并比较，保留对比证据和剩余差异。
5. **接入玩法。** 对照昼夜、栖地和活动频率说明习性变化。分别检查自然生成、固定预览、觅食、远近鸣声、图鉴和菜单。菜单用中文写具体动作。地图默认关，120 米查找单击一次只查一次。手动测试不代表自然触发成功。

<a id="rigging"></a>

### 骨架、蒙皮与动作制作

**先拟合目标骨架，反求绑定态网格，逐档写蒙皮，最后制作和编码动作。** 只改动作也要核对它所驱动的骨架和全部网格。下列数字来自 GTA VI 1.0.2.1 的 GBW 三种新增鸟，示例按 alpha.9 成品从零编号。换模板要重新读表。

#### 1. 以骨名为准建立映射

先按[实拍与造型](#real-references)确定眼喙、颈根、肩、腕、髋、跗关节和足底的位置。在 [flock.py](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/tools/flock.py) 分开选 `profile_source` 和 `drawable_source`。前者提供形体，后者提供网格、UV、蒙皮和兼容的关节轴。乌鸫用美洲知更鸫。夜鹭、夜鹰分别参考三色鹭和游隼的形体，当前保留家麻雀的三部件拓扑，各自拟合独立骨架。夜鹭用 [compressed_neck](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/tools/species/heron_transfer.py) 沿九节颈链的弧长取样，把 S 形曲线拟合到四节颈骨。不能把九节的索引或旋转直接写到四节上。

按骨名、左右侧和父链配对，核对绑定旋转、局部轴和尺度。对每根受影响的骨，按下列顺序填映射表。**同名骨在不同部件、不同档可以有不同编号。**

| 存储位置 | 解析方法 | 夜鹰左腕 `SKEL_L_Hand` 实例 |
| --- | --- | --- |
| 合并 GLB | `JOINTS_n` 的值是 `skins[0].joints` 的下标，取出节点号后读 `nodes[节点号].name` | 蒙皮序号 42 对应节点 42，两者相等只适用于这个样本 |
| 身体 ZDD | 每档单独在该部件的骨表里找 `joaat(骨名)` | 按 `+hi`、普通第一组、普通第二组、`+lo` 依次为 **43、43、28、28** |
| 羽翼 ZDD | 换部件重读局部骨表 | 同一顺序为 **30、30、29、29**。远景的 30 已是 `SKEL_L_Humerals_01_01`，照搬会绑到另一根骨 |
| 动作 ZCD | 在序列化轨道表里匹配 `(joaat(骨名), 轨道类型)` | 夜鹰鸣叫的左腕旋转是第 55 号轨道 |

另一个反例是 `FACIAL_C_Jaw`。乌鸫 GLB 的下颌是节点 **124**，夜鹰和夜鹭是 **125**，另一个节点为 `FACIAL_C_FacialRoot`。三鸟的 `teeth` 眼口部件局部表均为头 0、下颌 1。开喙前查清枢轴，单转下颌时上喙、眼球和后脑应保持稳定。

<details>
<summary>只读命令 · 打印成品里夜鹰左腕和下颌的四档局部骨号</summary>

在 GBW 源码仓库根目录、[构建依赖](Development.md)已就绪时运行。将 `$out` 指向要核对的同一份完整成品。换鸟或换骨时改 `bird` 和 `(piece, bone)`。本例核对局部骨表，顶点权重和逐帧检查见第 3、6 步。

```powershell
$out = Join-Path $PWD 'dist/Grand-Bird-Watch-0.8.0-alpha.9'
@'
from pathlib import Path
from struct import unpack_from
import sys
sys.path.insert(0, 'tools/species')
from build_birds import EXTRA
from check_lod_motion import LEVELS, zcd
from nested_lod import _Part

folder = Path(sys.argv[1]) / 'mods/stream/Kingfisher/addon'
bird = next(b for b in EXTRA if b.code == 'nightjar')
for piece, bone in [('body', 'SKEL_L_Hand'), ('feather', 'SKEL_L_Hand'), ('teeth', 'FACIAL_C_Jaw')]:
    indices = []
    for suffix, level in LEVELS:
        data = (folder / f'{bird.stem}_{piece}_00{suffix}.zdd').read_bytes()
        part = _Part(data, suffix == '', level=level)
        palette = unpack_from(f'<{part.bones}I', data, part.palette)
        if palette.count(zcd.joaat(bone)) != 1:
            raise ValueError((piece, suffix, level, bone))
        indices.append(palette.index(zcd.joaat(bone)))
    print(piece, bone, indices)
'@ | python -B - "$out"
if ($LASTEXITCODE) { throw 'Check the package path and joint palettes.' }
```

alpha.9 的三行结果依次为 `[43, 43, 28, 28]`、`[30, 30, 29, 29]`、`[1, 1, 1, 1]`。换模板后以实际骨名和父链为准。

</details>

#### 2. 按目标比例建立绑定姿势和独立 ZFT

1. 在 [rig.py](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/tools/motion/rig.py) 用 `pose` 读局部平移与旋转，用 `global_pose` 从父到子算 `G_child = G_parent @ L_child`。分开保存原始绑定姿势和用于对照实拍的摆姿。固定原生父链、关节顺序、绑定旋转和单位。把目标关节换到**已调整的父骨**空间，无缩放时 `t_child = R_parent.T @ (p_child - p_parent)`。先改近端再向末端递推。父骨已经带动的位移不要再加给子骨。
2. 在同一模型空间，按 `skins[0].joints` 的顺序更新整条受影响子链的逆绑定矩阵 `IBM = inverse(G_bind)`。若只改平移，可按 [heron_rig.py](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/tools/species/heron_rig.py) 保留原旋转精度，只重算平移。逐骨检查 `G_bind @ IBM` 近似单位矩阵，绑定态正向蒙皮后顶点应留在原处。
3. 如果在收翼、站立等姿势上雕形，按最终权重计算每骨 `S_j = G_pose_j @ IBM_j`，再求该顶点的 `A = Σ(w_j × S_j)`，其中权重和为 1。参考 [native_bird.py 的 solve](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/tools/model/native_bird.py)，解 `A[:3,:3] @ p_bind = p_goal - A[:3,3]`。按同一蒙皮实现反求法线并归一，刷新边界。用新绑定态重新摆姿，应还原目标表面。矩阵奇异先查错绑和权重。不要把摆姿顶点直接写成绑定态，否则播放时会叠加一次变形。
4. [build_birds.py 的 bake](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/tools/species/build_birds.py) 要求保留原 `skins` 和绑定旋转，独立拟合时平移应有变化。当前 `.zft` 只有 **0–123**，绘制骨架还含 **124、125** 两个面部枢轴，保留它们的原始局部偏移。`nodes[126]` 是外层变换节点。禁止把外层节点追加到蒙皮或动作关节里。
5. 用 `native_bird.fragment` 在工作区从已识别的 `FRAGMENTS` 样本生成 `crb_<物种>_rig_00.zft`。核对签名、骨数和原值，逐骨同步骨记录、局部矩阵和逆绑定矩阵的 XYZ 平移并回读。保留旋转和第 4 个浮点槽中的元数据。用 [registration.py](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/tools/registration.py) 同步 `rig_id`、`rig_model`、`.zkit` 两处骨架标识和 `metapeds.zmt` 的模型记录。未知布局先解析，不能按旧偏移写入。

#### 3. 给四档身体、羽翼和眼口分别写蒙皮

在 [geometry](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/tools/species/build_birds.py) 依次执行 `drawable → verify_drawable → write_skin`。无后缀文件额外执行 `fit_nested(..., nested_skin)`。三部件完成后再执行 `face_details → finish_low`。每鸟有 9 个 ZDD，实际要处理 **4 档 × 3 部件 = 12 组网格**。

1. 按指针定位每组独立的顶点声明、量化轴、骨表和边界。当前 vicerpf 导出普通文件时只给出 `+0x50`，用 [nested_lod.py](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/tools/model/nested_lod.py) 再处理 `+0x58`。禁止按缓冲区的物理先后猜档位。
2. 按 [drawable_skin.py](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/tools/species/drawable_skin.py) 核对合并高模和同部件高模的位置、原始权重。只用非零权重槽建立一一映射。合并高模 → 单件高模 → 按骨名找该档 GLB 关节 → 该档 ZDD 局部骨表。内嵌组直接用骨名哈希查本组表。缺骨、歧义、越界时停止该次导出，列出部件、档位、顶点和骨名，不能回退到骨 0。
3. 低模只在同部件已改区域插值权重，先合并同骨贡献再保留最强的 4 或 8 项。一起处理 `JOINTS_0/WEIGHTS_0` 和存在的第二组 `_1`。归一后乘 255 取整，残差给最大项。写回 ZDD 权重槽 16/17、索引槽 20/21，按实际声明取组数。重新从文件读字节，每顶点权重总和必须为 **255**，每个非零槽反查回预期骨名。零权重填充不能参与映射。
4. 原生眼口远档只剩一个三角面。先核对材质、顶点声明和骨表容量，再用本鸟高模的眼睑、眼球和舌部网格连同头、下颌两骨表补齐普通两组。最后用兼容的单列表结构承载修好的普通第二组，生成各部件的 `+lo`。保留对应的着色器、UV、顶点声明和更新后的包围盒。
5. **手工隔离检查**。在绑定姿势上分别只转左腕、右腕、下颌、颈根、脚趾，四档同一镜头查看实际受影响的顶点。左腕带动对侧或腹部就查骨表和权重。整段肢体绕错误中心转就查父空间偏移和逆绑定。复原到绑定姿势后再制作动作。

#### 4. 以目标骨长制作局部动作

用连续实拍标出支撑脚、起动、极值、停顿与回位。以目标骨架的绑定旋转初始化每帧。[rig.sample / project](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/tools/motion/rig.py) 按名称取局部旋转并做球面插值，保留目标关节的平移和骨长。直接投射要求父链和绑定局部轴一致。轴向不同时先取源骨相对绑定姿势的旋转增量，再换到目标局部轴，最后乘到目标绑定旋转上。用列向量、`C` 表示源骨局部坐标到目标骨局部坐标的换基时，`R_target = R_target_bind @ C @ (R_source_bind.T @ R_source_pose) @ inverse(C)`。骨链节数不同要重新分配弯曲并复核末端位置。当前直接投射函数不会自动完成这些修正。

用 [checked_pose](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/tools/species/build_birds.py) 检查 60 Hz 采样，含首尾共 `1 + round(秒数 × 60)` 帧。逐帧归一化四元数，若与前帧点积为负就整体反号。当前相邻帧点积要求至少 0.9。过零时不能逐帧强制 W 为正。除睡眠在自身伏姿闭环，其他动作首尾回该鸟的统一起姿。首尾相等仍要看接头前后的速度和支撑脚。

| 动作 | 制作与复查 |
| --- | --- |
| 乌鸫疾走、急停 | 从 `blackbird_walk.ground_pose` 的平足起步，躯干近水平、低头翘尾，停稳后抬头。按实拍分别设支撑相和摆动相。用所选 `walkTakes` 中的逐帧位移表控制实体前进，检查世界空间支撑脚滑动。固定预览只踏步，不把前进距离再写进根轨 |
| 乌鸫拔虫 | 在蒙皮后上喙内缘和下喙取夹点。当前知更鸫拓扑用顶点 430、404，各自核对头和下颌归属。用 `SKEL_Head`、`FACIAL_C_Jaw`、`MH_Nape_End` 建局部基，由 `field_clips` 重算 `wormBasis`、`pullGrip` 和夹住、拔出、吞下帧。[Worm.h](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/src/runtime/Worm.h) 按实时相位和骨点定位虫的顶端。改头喙后重标顶点和运行时距离校验，不能给虫中心加固定世界偏移 |
| 夜鹰鸣叫、睡觉、展翅 | 鸣叫用 `FACIAL_C_Jaw` 控制张口，`MH_Neck` 控制喉部，独立检查后脑稳定。睡姿压低身体、收脚，闭眼由 [NightjarOutfit.h](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/src/runtime/NightjarOutfit.h) 切第二套身体与眼口贴图。展翅分别核对肩、肘、腕和飞羽，检查翼根接缝和最低羽尖。三个动作独立验收 |
| 夜鹭静立、出击 | 先让双脚固定，按实拍分配颈链的微动。出击时用四节颈链展开和收回，检查头喙轨迹、肩背连接、脚底与回位。改腿长时同步调整运行时落脚高度 |

#### 5. 按原生读取方式写入 ZCD

统一调用 [assets.py 的 emit_clip / encode_pose](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/tools/runtime/assets.py)，不要直接套通用写入器的默认参数。

1. **根和坐标系**。当前 GLB 用米。先合成外层 `arm = R_y(180°) × q[126]` 和 `root = arm × q[0]`，用同一 `arm` 旋转根平移，再将高度加在 Y 上。转原生坐标时平移 `(x,y,z) → (x,-z,y)`，四元数 `(x,y,z,w) → (x,-z,y,w)`。写 `root_space='native'`，避免写入器再次转向。世界路径交给运行时。
2. **轨道**。按最终序列化表比对骨名哈希和类型的有序组合。alpha.10 三鸟的 15 段动作共用同一份 **89 条唯一轨道** 的布局，骨架关节数不能用于推算轨道数。喉部 `MH_Neck` 和下颌 `FACIAL_C_Jaw` 静止时仍写中立值。乌鸫显式输出全部 20 根趾骨，避免栖枝的蜷趾残留到地面。翠鸟返枝另保留 `SKEL_Pelvis` 常量轨，不套用三鸟的 89 轨约束。
3. **四分量路径**。三鸟除 `calling` 外走 `direct=True`。活动旋转用 `kind 4` 一次写完整带符号 XYZW，避免精简骨架上二次读取共享槽位。静止旋转用 `kind 0` 整四个一组，余下的用 `kind 2` 显式写四分量。此路径不得有 `kind 7`。
4. **压缩路径**。夜鹰鸣叫和翠鸟用 `grouped_channels`。对整条动态旋转轨选 `argmax(min_t(abs(q_t)))` 省略最稳定分量。其余三个标量连续写到槽 0、1、2，只有 `kind 7` 指定重建位置。不要按原 XYZW 位置在三个槽中留洞。
5. **末组每一项都有效**。原生解码器对 `kind 2` 和 `kind 7` 每次读四项。`check_groups` 要求各自计数等于实际条目数、可被 4 整除且每项满足 `0 ≤ slot < 4 × track_count`。缺选择器就把真实固定旋转等价改写为 XYZ 加重建 W，剩余常量标量可改写为等值采样。不得拿 0 或越界地址凑数。0 会指向第一轨。这与蒙皮中可忽略的零权重槽不同。

**固定反例**　旧夜鹰鸣叫末组为 `[83, 123, 282, 356]`。89 轨只允许 0–355，`356 // 4 = 89`，越过最后一条轨道 88。alpha.9 的 `wildlife@gbw_nightjar_m08_call.zcd` 实际末组为 `[83, 123, 135, 282]`。按真实轨道重新分组，不能把这个结果硬编码给其他动作。旧样本必须被 [test_loader_rejects_the_previous_nightjar_tail](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/tests/test_motion_packing.py) 拒绝。

#### 6. 从成品重新驱动目标骨架

在 GBW 仓库根目录运行下列离线回归。依赖准备见[构建与依赖](Development.md)。重点检查 [骨表与权重](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/tests/test_bird_skin.py)、[多档布局](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/tests/test_lod_geometry.py)、[轨道编码](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/tests/test_motion_packing.py)。测试夹具只能验证相应算法，改动资源后还要按[构建步骤](#qa)执行 `-BuildOnly` 生成新包。

```powershell
python -B tests/regression.py
if ($LASTEXITCODE) { throw 'GBW regression failed.' }
```

**构建时自动检查**　`assets.unpack_pose` 按实际轨道表解码，包括根轨。[check_motion.py](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/tools/species/check_motion.py) 另用 vicerpf 解码 ZCD，只将非根局部旋转按骨名放回本鸟拟合骨架，再用 [check_lod_motion.py](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/tools/species/check_lod_motion.py) 读取真实 ZDD 蒙皮。取同一版的骨架、动画和网格，核对每段日志里的 `PASS native motion`、乌鸫的 `PASS claw contact` 和 `LOD ... frames x 4 levels x 3 parts`。alpha.10 的三鸟基线是 **15 段、3,552 帧、180 个动作与档位及部件组合**，不含翠鸟。上一版 alpha.9 为 8 段、2,132 帧、96 个组合。

| 本项目现行上限，均按物种缩放前的模型原尺 | 失败时先查 |
| --- | --- |
| 非根旋转误差 ≤ 0.3°，关节位置偏差 ≤ 0.35 mm | 查首个错误帧的骨名、父链、轴变换、通道顺序和符号。只在切动作后错就查漏写的中立轨 |
| 乌鸫支撑误差 ≤ 0.15 mm，疾走时每只脚至少抬起 3 mm，首尾双脚着地 | 查脚趾实际蒙皮后的最低点、支撑相和根运动。静止动作检查双足全程接地 |
| 原重合顶点分离 ≤ 1 mm，相邻帧顶点位移 ≤ 19 mm | 查首个异常顶点的非零骨名与权重。只在中远景出现就先取出普通第二组和实际使用的 `+lo` |
| 相对首帧的边长增长，羽翼 ≤ 3 mm，其余 ≤ 11 mm。逐帧包围盒相对高模偏差，羽翼 ≤ 8 mm，其余 ≤ 14 mm | 查是否把姿势烘了两次、局部骨表错位、变形只更新了高模。眼口四档解码数组须一致，夜鹰羽尖不得低于模型 Y = −0.0538 m |

**交付前另做**　保存动作名、帧号、部件、档位、骨名、实测误差和实拍对照。按[实机清单](FieldTest.zh-CN.md)核对往返过档、上一动作中断、连续点选、恢复静止和旧版仍驻留。离线结果不能证明实机混合、换档、挂点或稳定性。

**定向热更新**　动作数据有变就给 `MOTION_REVISION` 分配新后缀，旧后缀留在 `PREVIOUS_MOTION_REVISIONS`。同步更新字典哈希，重新生成物种与动作 `.inc` 并构建 ASI。按[发布与复核](#qa)确认新字典注册后再切插件。若连 `.zft`、`.zkit` 或共享表也要改，当前 `hot` 和 `hot-models` 不能原位替换驻留骨架。未能成套注册并重绑前，保留兼容的旧代，禁止把依赖新骨架的动作单独切上去。

<a id="plumage"></a>

### 羽色贴图制作

适用于 GTA VI 1.0.2.1 的 GBW 鸟类颜色图。新资源在工作区构建，原版 TTDB 只读。**制作增量文件和让已打开的贴图池接受新键是两个步骤。** 当前外置 VISE 0.9.7 可以对已注册键请求贴图，尚未验证能在运行中为已打开的池追加或替换贴图数据。下列第 1–4 步不改变游戏和外置加载器。

#### 1. 按实拍划分羽区，按实际网格画图

从同种自然光照片取头顶、眼圈、喙、喉、胸腹、背、覆羽、飞羽和尾羽的相对色差。对照侧视与背视确定色块边界，避开逆光和反光区。用实际导出的身体、羽翼和眼口网格定位 UV 岛，尤其检查眼睑、嘴角、翼根和羽缘跨缝处。展开图上相邻的像素不一定属于同一羽区。

为新增物种实现 `textures(body, feather, teeth)`，返回下表三张 `uint8`、512 × 512 RGBA 图。只重绘 RGB，[build_birds.py 的 paint](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/tools/species/build_birds.py) 会逐像素检查供体的 Alpha 蒙版是否保留。不要把透明羽缘填实，也不要把光照阴影直接画进底色。以 `crb_nightjar_m_00` 为例。

| 返回项和源图后缀 | 采样部件 | 外观选择 |
| --- | --- | --- |
| `body` · `_body_c0_000_ab.png` | 身体和 `teeth` 眼口内层 | `kit0`，`default` 指向 `kit0`。夜鹰睁眼 |
| `body_female` · `_body_c0_001_ab.png` | 身体和眼口内层一起切换 | `kit1`、`kit2`。夜鹰把这一槽用于闭眼，沿用原有字段名 |
| `feather` · `_feather_c0_000_ab.png` | 单独的羽翼部件 | 所有外观共用 |

在工作区用贴图后的模型检查正、侧、背视图和收翼、展翼、开喙、闭眼姿势。用相同镜头与实拍并排比较，发现花纹跨缝错位就回到 UV 和蒙版修正。

#### 2. 固定最终名称、键和增量文件

1. 在 [textures.py](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/tools/textures.py) 用 `ttpf.read_pool_directory(game / STORE)` 读取 `data/ttdb/peds/ttdb_peds_2_3.ttpf` 的目录。新增贴图用 `dgtex.allocate_add_name(stem, pool, STORE)`，其中 `stem` 是不带扩展名的源图名。确认 `dgtex.mm3_64(最终名) == key`、`key > pool["keys"][-1]`、`(key & 3) == 2`，并排除本包及其他模组的键冲突。已发布的键不重新分配。
2. 在 [flock.py](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/tools/flock.py) 的 `Species.layers` 按上表顺序保存后缀编号和 64 位键。翠鸟的三项直接保存在 `tools/textures.py`。源图名、带后缀的最终名、增量文件路径分别管理，不能用文件路径计算材质键。
3. 由 `build_textures` 读取模板 `0x01D1771379AAC256`，确认 BC7 sRGB、格式 99、模式 4。用 `ttpf.encode_png(png, 99, 8, 4096)` 生成 512 到 4 像素的八级 mip，按模板分为 8192、16384、65536、262144 字节四块。用 `dgtex.write_dgtex` 写 `dgtex.ADD` 到候选包的 `mods/textures/Kingfisher/`。保留模板格式位，运行时地址交给提供者分配。禁止 `REPLACE`、整池重定向和写入 `data/ttdb` 联接。

**可复核实例**　夜鹰闭眼源图 `crb_nightjar_m_00_body_c0_001_ab.png` 的最终名为 `crb_nightjar_m_00_body_c0_001_ab_734`，键为 `0xFFFA928902C682AE`，增量文件为 `nightjar_body_female.dgtex`。闭眼外观的身体和眼口表面都要引用这个键，保留模型的睁眼默认键。

#### 3. 把键接到实际渲染的每个部件

使用 [registration.py](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/tools/registration.py) 一次合并并输出模组自己的表，检查原有行未改动。

| 位置 | 写入和核对 |
| --- | --- |
| `metaped_textures_c.zmt` | 每个颜色图追加一行，写最终键和源图 RGB 均值，Alpha 为 255。均值只用于回退，不能代替像素数据 |
| `metapeds_c.zmt` 和 `.zdd` | 每个部件登记普通、`+lo`、`+hi` 三个模型键。每份 ZDD 的 `DiffuseTex` 默认键为身体及眼口用 `body`、羽翼用 `feather`。普通文件内两组网格都要验证，共四档 |
| `kitped_definitions.zmt` 和 `.zkit` | 保留外观选择器和默认别名。逐项沿外观 → 部件 → 表面读取网格键和贴图键。切第二套时，身体和眼口同时使用 `body_female`，羽翼不变 |
| [Plumage.luau](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/src/scripts/Plumage.luau)（安装名 `KingfisherPlumage.luau`） | 按物种注册顺序，每鸟依次列身体、第二套身体、羽翼。键用 16 位十六进制字符串，调用时加 `0x`，避免 Luau 数值丢失精度。增减物种时同步调整状态位、消息宽度、解析和测试 |

#### 4. 从成品反向核对

用[构建步骤](#qa)执行 `-BuildOnly`。在合并表转为增量补丁之前，构建器会运行 `tools/verify_registration.py`、`tools/check_colors.py` 和 `check_vfs.exe`。四鸟基线应追加 12 张、替换 0 张，原表条目不变。解码全部 96 层 mip 比对源图，验证 16 个外观入口和全部 LOD 的材质。新增物种时按每鸟三张、四个外观扩展检查。

对已经发布且与本地源图同版本的外置目录，可从仓库根目录再次只读检查。下面的 `$game`、`$runner` 取[发布与复核](#qa)中的实际路径。

```powershell
python -B tools/check_colors.py --game $game --mods "$runner/mods" --images build/kingfisher
if ($LASTEXITCODE) { throw 'Check the failed texture, outfit or LOD before continuing.' }
```

该命令会检查仍保留的旧模型。打包后只含增量补丁的目录缺少合并表，不要把它作为 `--mods` 传入。

#### 5. 定向热切和实机确认

- **改了图像或材质键**。必须先具备能并存注册新数据、确认读取和切换引用的实时接口。当前 `hot` 不支持原位覆盖已驻留的 `.dgtex` 或共享表。缺接口就保留现有代际，候选文件留在工作区。脚本重载、VFS 重扫和复制文件都不能完成这一步。
- **只改已注册键的请求逻辑**。确认 `vise-textures` 已提供目标池的索引和分块表，Luau 监视器可用。按改动定向更新 GBW。进入自由探索后，[Plumage.h](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/src/runtime/Plumage.h) 发送 `gbw:pool`，独立脚本调用 `vise.gameui.texture_set` 请求并持有引用。切换 ASI 时保留脚本，服务断开停止新请求。禁止全量重载。此方案对鸟类材质的最终呈现仍需实机验证。
- **分别核实读取和画面**。用 `check-log`、`check-hot` 核对同一进程和提供者的记录。四鸟版要有 12 个键注册、当前脚本回执 `mask=FFF provider=serving`，每鸟至少有一张身体图和一张羽翼图的有效读取。若只看到一套身体图，另一套外观还未单独证实。切换外观并拉近拉远，检查眼口、羽缘、翼根和体色。只有 `3/3` 或缓存计数不能证明画面正确。

| 症状 | 先检查哪里 |
| --- | --- |
| 四种鸟一起白 | 当前提供者是否已卸载或进入 `standby`，目标池是否同时提供索引和分块表。断开时不要再改像素或反复重载 |
| 只有闭眼或另一套外观白 | 第二套身体键及其读取，`.zkit` 的身体与眼口是否一起切换，夜鹰外观请求是否应用 |
| 只在远景白或拉伸 | 实际绑定的文件代际、普通 ZDD 的第二组网格、材质索引和骨权重。找出仍在使用的旧文件 |
| 只有羽翼破洞或白边 | 独立羽翼键、UV、供体 Alpha 蒙版、压缩后低分辨率 mip |

### 复发记录与固定回归

`a7f1efe` 保存了 alpha.9 的开发现场。该提交没有实机通过结论。以下是这轮反复出错的原因及每次相关改动都要覆盖的条件。

| 复发原因 | 如何重现和拦截 | 仍需实机确认 |
| --- | --- | --- |
| 白模排查停在源图、文件或键注册。全量重载后旧服务的读取记录仍在 | 先查当前提供者是否待机。用 `tools/check_colors.py` 回读每张图所有 mip、kit 和材质。核验同一提供者的注册、脚本回执、每种鸟的身体和羽翼读取。用仅乌鸫有读取、进程不匹配、服务重载作为反例 | 两种身体外观、羽翼、喙和闭眼颜色。菜单的 3/3 只代表接口报告就绪 |
| 用近景和夜鹰鸣叫的成功推断其余动作。普通 ZDD 里还有第二组网格 | `tools/species/check_motion.py` 和 `tools/species/check_lod_motion.py` 从成品按动作逐帧检查 `+hi`、普通两组、`+lo`，每档覆盖身体、羽翼、眼和口腔。比较骨索引、权重、边长、接缝和落脚。重点复测夜鹰睡觉与展翅、乌鸫急停与拔虫 | 同动作拉近拉远及往返过档。眼睑不消失，翼根不拉伸，蚯蚓夹在喙间并随吞咽消失 |
| 把崩溃前最后一次操作当作根因，改了切换时序仍漏掉压缩轨道越界 | 按进程和时间查首个异常。保留旧夜鹰末组越界样本，`tests/test_motion_packing.py` 检查四路解码的每个索引。宿主覆盖快速连点、跨物种、取消、超时、动作中热切。先回收测试鸟与道具，清理失败不再生成 | 按原操作顺序连测。不同异常分别记录，不能用一次播放完成推断无崩溃 |
| 资源计数漏掉排队、120–145 米仍在场的鸟和异常退出路径。整卡峰值无法归因 | 验证排队上限、远离、死亡、卸载交接和多轮清理。对比 `resources` 中任务、模型、动作、服装和道具的基线与净变化。模拟宿主只能验证资源所有权 | 固定进程、场景、视角和画质，多轮记录清理后稳定的专用显存。用[只读采样方法](Development.md#texture-verification)对照不播放时的变化 |

每次记录 **提交和包哈希、触发步骤、失败证据、改动、旧版失败与新版结果、未验证项**。多个分工结果合并后，在同一份候选包上复测。若仍出现原症状，回到第一步，不重复发布相同修补。

<details>
<summary>历史资料 · 0.7 单鸟标识、表结构与双鸟计算示例（非现行操作步骤）</summary>

## 历史算例

本文以 Grand Bird Watch 0.7.0-beta.2 的普通翠鸟实现为例，适用于 GTA VI 单机 1.0.2.1、VISE 0.9.5 和 vicerpf 0.7.0。算例保留当时的注册名和计数。源码路径和命令按当前仓库根目录填写，源码与安装文件的对应关系见[组件表](Development.md#components)。

**完成标准**　麻雀、翠鸟和新鸟能同场出现。新鸟有独立模型、野外生成规则和图鉴记录，能单独调试。卸载后原版内容保持完整。本文以第二种小型鸟为例，沿用家麻雀骨架。换用其他骨架时，需要重新核对部件、关节、动画和落脚点。

> **算例边界**　以下计数均采用 0.7 单鸟基线。下文的双鸟计数、物种清单和共享表合并是扩展时要实现的改动。示例代号 `pitta` 用于演示命名和计算，仓库未实现这个物种。没有可直接调用的新增鸟种命令。

**按任务查阅**　[标识](#ids) · [模型与贴图](#mesh) · [合并计数](#tables) · [野外生成](#spawn) · [动画与鸣声](#behavior) · [图鉴](#guide) · [验收与排错](#qa)

## 1. 先确定哪些东西共享

最容易出错的做法是把翠鸟目录复制两份，各自安装。两套安装器都会写入同一批 VFS 路径，即使文件夹和插件名不同，也会发生冲突。采用**一个合并包、一套共享表、每种鸟独立的资源和行为参数**。

| 所有权 | 需要准备的内容 | 验收条件 |
| --- | --- | --- |
| 每个物种 | 模型名、骨架名、部件和外观、贴图键、种群成员键、发现名、简介、照片键 | 同类标识在原版和所有新增物种中唯一 |
| 每个物种 | 参考照片、体长和翼展、脚底落点、喙尖、飞行高度、栖地、食性、鸣叫和来源 | 明确量纲、允许偏差、对应动作和录音授权 |
| 整个包 | 4 张模型表、1 张种群表、2 张发现与统计表、可选的进度网格 | 每个目标路径只输出一次，保留原版顺序与已有鸟种标识 |
| 整个运行时 | 物种查询、共享池发布、点位占用、任务清理、菜单路由、安装收据 | 同一只实体只能由一个控制器驱动，刷新和卸载不误删其他鸟 |

建议把下面这张表复制到新物种的开发记录。先填完整，再按同一份数据生成 Python、C++ 和 Luau 所需的常量。固定物种顺序，后续只追加，避免已有图鉴条目移位。

| 字段 | 翠鸟基线 | 新物种填写 |
| --- | --- | --- |
| 物种与参考来源 | 普通翠鸟，*Alcedo atthis* | 中文名、英文名、学名、照片及视频出处 |
| 模型和骨架模板 | `crb_sparrow_house_m_00` | 模板名、兼容的动作组、需重做的骨骼 |
| 外观 | 同一模型，雄鸟黑喙，雌鸟下喙橙色 | 雌雄、季节、幼鸟差异及各自 kit |
| 生境与行为 | 水边高栖点，悬停、潜水、叼鱼、敲击、吞咽 | 栖点类型、高度范围、生成池、昼夜条件、受惊与返回策略 |
| 鸣声 | 起飞 Call，栖息 Sing | 每段录音、触发状态、间隔、许可和署名 |
| 回归样例 | 原版麻雀、普通翠鸟、新鸟 | 可重现场景、镜头方向、预期数量、截图或日志 |

<a id="ids"></a>

## 2. 分配标识，先做一次只读核对

用 [registration.py](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/tools/registration.py) 中的常量对照下表。模型的 32 位 ID、64 位模型名和种群成员键各有用途。**种群成员键**标识一种鸟，**池 ID** 标识一组可选动物，多个成员可以加入同一个池。

| 字段 | 翠鸟 | `pitta` 演算示例 |
| --- | --- | --- |
| 模型名 | `crb_kingfisher_m_00` | `crb_pitta_m_00` |
| `NEW_ID` / `NEW_MODEL` | `E8649257` / `735D8FC33BE110F2` | `8A74B7EF` / `1CE3E8AA93DDD8FB` |
| 骨架名 | `crb_kingfisher_rig_00` | `crb_pitta_rig_00` |
| `RIG_ID` / `RIG_MODEL` | `3619A573` / `643CCB820ACC37F0` | `79407BF5` / `FEADAE2E6AF0E042` |
| `POOL_KEY` | `AB3FFDFF` | 候选 `93264690`，由自定义名称 `gbw_pitta_population` 计算 |
| `DISCOVERY` / `DISCOVERY_ID` | `discoverable_name_kingfisher_common` / `2EB683EA` | `discoverable_name_pitta_demo` / `DA5EA71B` |
| 简介 ID / 图片键 | `86452858` / `5D98EC369243F54E` | `3497A4CF` / `FBD56AD6F3EC50A0` |

在仓库根目录打开 PowerShell 7。以下变量供后续命令复用。

```powershell
$game = 'D:\Games\GTA VI'
$runner = 'D:\VODKA'
$tool = 'D:\Tools\vicerpf.exe'
$names = 'D:\Tools\names.txt'
& $tool hash joaat crb_pitta_m_00 crb_pitta_rig_00 gbw_pitta_population discoverable_name_pitta_demo PROG_DISC_ANIMALS_PITTA_DETAIL
& $tool hash name64 crb_pitta_m_00 crb_pitta_rig_00 grid_gbw_pitta_photo
```

以上数值可用 vicerpf 复算。实际接入前逐表检查空位和重复键，并在游戏中回读模型。遇到已有定义指向其他模型时更换候选键。保留已发布物种的键。另查以下三处容易漏掉的限制。

- **字符串长度**　`registration.replace_exact()` 与 `tools/model/native_bird.py::fragment()` 在定长字段写入名字。逐项比较含后缀和结束符的字节数，过长时缩短内部代号。保留可读的图鉴全名。
- **运行时常量**　检查 `src/runtime/GrandBirdWatch.cpp`、`src/runtime/kingfisher/DebugScale.h`、`src/runtime/HeronPools.h`、`src/runtime/Locator.h` 的模型判断。把全局单一模型判断改成按物种查找。否则手动生成能成功，自然生成、定位或放大仍可能操作翠鸟。
- **外观标识**　分别计算部件变体、`kit0/kit1/kit2/default` 的 JOAAT，以及每个部件各级细节文件名去扩展名后的 name64。雌雄共用一个物种时，雌鸟 GLB 只用于预览。

<a id="mesh"></a>

## 3. 做模型、骨架和贴图

1. **选模板并留基准。** 由 [build_model.py](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/tools/model/build_model.py) 导出原版各部件和带骨架的组合模型。把新鸟的中间文件、预览和缓存分目录。检查 `tools/runtime/assets.py::ensure_sources()` 与 `tools/model/native_bird.py::bake()`，当前两者共享 `build/kingfisher-fish/perch` 下的麻雀栖息姿态。
2. **先校轮廓。** 在 `tools/model/sculpt.py` 和 `tools/model/native_bird.py::study()` 接入新鸟造型。用同一姿态和镜头比较侧面、正面、斜上方及展翼。逐项看头喙交界、眼位、喙角、颈长、翼根、尾长和脚底。翠鸟专用的缩颈、短腿、金属蓝羽和喙色检查要换成新鸟自己的目标。
3. **再校动态。** 沿用模板拓扑时，保持索引、UV、蒙皮权重和关节层级。需要挪动关节时，同步求解局部变换和逆绑定矩阵，在独立 `.zft` 写入。用栖息与振翅两种姿态复核，避免把静止折翼角度烘进网格。以米记录脚底相对实体原点、喙尖相对头骨的偏移，另外验证 10 倍预览。
4. **补齐全部细节级别。** 麻雀模板的 `body / feather / teeth` 各有默认、`+lo`、`+hi`，共 9 个 `.zdd`，另有 1 个 `.zkit` 和 1 个 `.zft`。临时编译可用供体文件名，最终 `mods/stream/<包名>/addon/` 只允许独立名字。检查 4 个外观入口，翠鸟的 default 指向 kit0，kit1 和 kit2 使用雌鸟贴图，body 与 teeth 要配套。
5. **追加贴图。** 使用 [textures.py](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/tools/textures.py) 和 VISE 的 `dgtex.ADD`。当前模板要求 512×512 RGBA、BC7 sRGB、8 级 mip、4096 字节对齐，保留透明通道。源 PNG 名与最终带后缀名分开记录。让 `.zdd`、`.zkit`、材质表和 `.dgtex` 使用同一个最终键。

本地已有 VISE 依赖后，可运行以下只读脚本分配候选贴图名。每个物种都要检查与本次构建其他新增键的冲突。确定后将名字和键固定在物种清单中。

```powershell
@'
import sys
from pathlib import Path
sys.path.insert(0, "tools")
from textures import sdk, STORE, TARGET_ALBEDOS
dgtex, ttpf = sdk()
pool = ttpf.read_pool_directory(Path(sys.argv[1]) / STORE)
used = set(TARGET_ALBEDOS.values())
for part in ("body_c0_000_ab", "body_c0_001_ab", "feather_c0_000_ab"):
    name, key, _ = dgtex.allocate_add_name("crb_pitta_m_00_" + part, pool, STORE)
    assert key > pool["keys"][-1] and (key & 3) == 2 and key not in used
    used.add(key)
    print(name, f"{key:016X}")
'@ | python -B - $game
```

例如本版原始池得到 `crb_pitta_m_00_body_c0_000_ab_6` 和 `FFFA7966F18525D6`。不要复制整个 `.ttpf`。启动器的 `data/ttdb` 可能是指向原游戏的目录联接，禁止向其中写入或清理文件。

<a id="tables"></a>

## 4. 一次构建所有共享表

以 [build.ps1](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/tools/build.ps1) 为入口。把“读取并校验原版 → 依次追加所有物种 → 统一更新计数与校验值 → 输出一次 → 从成品重读”作为每张共享表的处理顺序。保留原版 SHA-256 和结构检查。游戏升级或供体变更时重新核对布局，不能靠删除断言让构建通过。

### 计数对照

下表的双鸟列假设两种新增鸟都沿用麻雀部件、各有三张独立贴图、都进入小鸟池和图鉴。不同模板按实际清单求和。原版输入列用于校验来源，输出列用于校验成品。

| 检查项 | 原版输入 | 仅翠鸟 | 翠鸟与新鸟 | 负责代码 |
| --- | ---: | ---: | ---: | --- |
| `metapeds.zmt` 模型行 | 2714 | 2715 | 2716 | `tools/registration.py::add_ped` |
| `kitped_definitions.zmt` 已用槽，容量 4096 | 2716 | 2717 | 2718 | `add_kit_definition` |
| 新增网格目录行 / 新增贴图目录行 | 0 / 0 | 3 / 3 | 6 / 6 | `add_asset` |
| 独立模型流文件，不含动画和道具 | 0 | 11 | 22 | `tools/deploy.py`、`tools/check_vfs.cpp` |
| VISE 新增贴图 / 替换贴图 | 0 / 0 | 3 / 0 | 6 / 0 | `tools/textures.py`、`tools/check_vfs.cpp` |
| 小鸟池 `0x77357E99` 成员 | 12 | 13 | 14 | `src/runtime/HeronPools.h` |
| Birds 集合 / 剧情统计 / 启用网格后的卡片 | 60 | 61 | 62 | `tools/guide.py`、`tools/progress_card.py` |

**模型表。** [registration.py](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/tools/registration.py) 从原版复制一条 384 字节的模型记录。前 24 字节依次为 64 位模型名、两份 32 位 ID、64 位骨架名，偏移 184 为发现名 ID，372 为种群成员键。按新增行数更新数量和容量。当前实现要求末块小于 `0x100000` 字节，翠鸟版块长 1,042,560 字节，按 `(0x100000 - 1 - 1042560) // 384` 还可追加 15 行。这只是单块上限，其他表也要单独检查。

**外观与资源表。** 把写死的 2717 改为原已用数加新增槽数。按 `kit_slot()` 的线性探测规则找槽，修改 [verify_registration.py](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/tools/verify_registration.py) 中假设首选槽必为空的检查。按物种校验 kit、骨架和 LOD 引用。保留所有原始字节及已有选择器，最后统一 `seal()`。当前 `len(outputs) == 15` 只覆盖 4 张共享表和 11 个翠鸟文件。双鸟同模板合并时应为 26。

**安装与验证。** [deploy.py](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/tools/deploy.py) 的 `MODEL_FILES / FILES`、[manage.py](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/tools/manage.py) 的 `STREAM / CORE / GRID / ALL` 和 [check_vfs.cpp](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/tools/check_vfs.cpp) 都要覆盖整个包。检查器目前只读 `textures/Kingfisher`、筛选 `crb_kingfisher_`。扩展后逐个校验文件、键、VFS 路径及无重名的流文件主名。检查 6 个共享挂载路径和可选图鉴数据集，禁止挂载整张种群表，禁止提交包含原版麻雀主名的覆盖资源。

<a id="spawn"></a>

## 5. 让鸟真正出现在野外

分开验证三个来源。能在菜单生成，只证明指定模型能被创建。

| 来源 | 实施方式 | 通过条件 |
| --- | --- | --- |
| 原生种群 | 在 [HeronPools.h](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/src/runtime/HeronPools.h) 按生境选择池，复制相容成员并写入独立成员键。保留原始权重和顺序，麻雀专用洗浴池 `0x49043F5B` 保持原样 | 用 `GET_NUM_MODELS_IN_POPULATION_SET` 读数量，再用 `GET_PED_MODEL_NAME_IN_POPULATION_SET` 按索引逐个核对 64 位模型值 |
| 模组栖点生成 | [Habitat.h](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/src/runtime/Habitat.h) 决定候选区域和抽签，[Shore.h](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/src/runtime/Shore.h) 提供点位，`src/runtime/LowFlight.h` 跟踪归属 | 记录候选、抽签、排队、成功实体和存活数。两种鸟不能抢同一个落脚点 |
| 调试鸟 | `src/runtime/DebugMenu.h` 选择目标物种，`src/runtime/GrandBirdWatch.cpp` 排队，异步回传后验证句柄和模型 | 手动、捕猎和动画预览鸟不计入野生数量，刷新后仍可单独移除 |

### 必改的单鸟假设

- **成员数正确但模型返回 0。** 检查 [HeronPools.h](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/src/runtime/HeronPools.h) 的 `BirdDefinition`。当前只为一个缺失键提供定义。多鸟共用一个按键查找的注册入口，优先保留已有定义，逐种核对供体与模型。原生回读失败时放弃本轮发布，恢复自己仍持有的变更。
- **两个物种进同一湿地池。** 湿地池最多有 6 个原始成员，小鸟池有 12 个，`Copy::members[13]` 给小鸟池只留了一个空位。改为按原成员和实际新增成员总数分配，发布前校验容量。同步调整 `prepare / install / intact`、`Habitat::sample` 的 `count > 7` 和末项匹配逻辑。按实际成员键找索引，两个物种不可能同时位于末项。不要让两份插件各自交换同一张表。
- **生境不同。** 翠鸟的 7,946 个水边点和 2,698 个高点来自 [perch_sites.py](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/tools/perch_sites.py)。原生点给出活动与坐标，不保证一定有树枝。林鸟、地栖鸟需另定地形和场景条件，并同步改 `src/runtime/Shore.h` 的静态计数、`waterCount` 条件、地图及测试。避免给所有鸟套用水面、鹭群和捕鱼条件。
- **概率与计数。** 开启 Auto Perch Scan 后（默认关闭），每 4.5 秒扫描 120 米，区域间距 28 米，默认倍率 3x。栖点抽签概率为 `min(倍率 / 当前池成员数, 1)`。例如池从 7 增至 8，3x 从 42.9% 降到 37.5%，7x 也只到 87.5%。同步修改菜单说明和测试。给各物种定义竞争规则，分开统计本轮 `Bird Refill` 与当前野生存活数。原生引擎抽取另有权重。

<a id="behavior"></a>

## 6. 接入行为、动画、鸣声和菜单

1. **独立控制。** 给每只受控鸟保存物种、实体句柄、生成来源、栖点、当前动作和时间。先验证栖息 → 起飞 → 飞行 → 降落 → 栖息，再按生态增加觅食。`src/runtime/kingfisher/` 下的 `Watch.h`、`TestFishing.h`、`Feeding.h`、`FlightSheen.h` 和虎鲨道具只适用于对应行为。新鸟没有捕鱼需求时跳过整条链。鱼使用独立的 `gbw_kingfisher_prey.zdr` 和 `.ztyp`，不要占用原版道具槽位。
2. **逐段看骨架。** [catalog.py](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/tools/runtime/catalog.py) 在构建时读取本机麻雀动画，当前有 81 个鸟用片段和 3 个翠鸟片段。更换模板时重新索引并过滤人类骨架。用 `更多通用动作 → 选择动作 → 动作编号 → 播放所选动作一次` 以原速看单段。预览鸟关闭 AI，离地 2 米，播一次定格。检查翼根、手腕、脚、头颈和喙。先点 `清除所有测试鸟` 再热加载。
3. **校准实际行为。** [Clips.h](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/src/runtime/Clips.h) 分开处理动画和路线时钟。翠鸟振翅 4 倍速，起飞和降落使用截取片段，喂食另有计时。新鸟据参考视频设定翼频、过渡和停顿。分别测试着陆、受惊、任务中断、濒死及引擎接管物理。叼物的鸟还要重新测量咬合点和脚底支点。
4. **使用可分发的野外录音。** 录音和署名按物种放在 `assets/audio/` 下。在 `tools/runtime/call.py`、`src/runtime/Call.h` 和 `src/runtime/GrandBirdWatch.cpp` 的 `Whistle` 分别处理音频、混音和触发条件。记录物种、录音者、来源、授权、截取区间和处理方式。区分 Call 和 Sing，检查飞行、栖息、受惊、捕食时的触发与静音。更新 `.gitignore` 白名单、署名、打包和测试。
5. **调试入口。** 用中文标明鸟种和动作，生成、定位、预览和计数都绑定所选物种。检查地图事件 `kingfisher:perches` 的发送与接收端，防止地图和图标串种。菜单回调只传请求，由游戏脚本线程处理实体。

<a id="guide"></a>

## 7. 图鉴、照片和双语简介

1. [guide.py](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/tools/guide.py) 从原版 60 项读取 Birds 顺序，追加所有物种的发现名。以同序哈希更新剧情统计，检查第 22 块的引用和第 46 块的实际数组。保留翠鸟第 61 项，新鸟第 62 项。沿引用回读数量、容量和内容，旧数组残留不能作为验证依据。
2. [progress_card.py](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/tools/progress_card.py) 在一次构建中插入所有新卡片。锁定和解锁面板用同一发现名。保留当前网格映射的文件主名 `progressdataset_core_kf_w94sfza`，只输出一份合并数据集。检查 Birds 的末尾和紧邻的下一个分类，确认无错位后再更新成品摘要。不得覆盖整个 `ui_content.rpf`。
3. 通过 `src/runtime/GrandBirdWatch.cpp::DiscoveryName` 注册标题，通过 [BirdGuide.luau](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/src/scripts/BirdGuide.luau)（安装名 `KingfisherGrid.luau`）注册独立简介和本地图片。照片用新键和单独路径，支持缺图时显示文字。检查简中与英文、发现前后、雌雄共用、原有卡片未变。当前 `--grid` 只控制可选网格，集合与统计随核心包安装。

</details>

<a id="qa"></a>

## 发布与复核

从 GBW 仓库根目录执行。完整构建会准备依赖、运行严格回归、回读成品并检查插件。开发时在依赖已就绪的环境可单独运行 `python -B tests/regression.py`。检查失败先定位首个错误，勿复用旧输出冒充本次结果。每次全量构建选新输出目录，注意 `build/` 的共享缓存。

```powershell
$game = 'D:\Games\GTA VI'
$runner = 'D:\VODKA'
$tool = 'D:\Tools\vicerpf.exe'
$names = 'D:\Tools\names.txt'
$out = Join-Path $PWD ("build/birds-" + (Get-Date -Format 'yyyyMMdd-HHmmss'))
python -B tools/manage.py check --runner $runner --game $game
if ($LASTEXITCODE) { throw 'Verify the existing external installation first.' }
.\Setup.ps1 -Game $game -Vicerpf $tool -Names $names -Output $out -BuildOnly
```

以上命令针对已有四鸟版，路径按实际环境填写。纯构建可以只执行 `Setup.ps1 -BuildOnly` 并传入游戏、工具和输出路径。游戏及指向游戏的联接全程只读。发布前按包清单、已有收据和活动代际列出变更，核对归属、冲突和备份。构建与发布分开执行。

| 改动 | 如何应用 | 如何确认 |
| --- | --- | --- |
| 仅 ASI 或 Luau，例如 alpha.8 到 alpha.9 | 新包执行 `hot`。脚本变更先确认监视器可用，插件变更才用 **只重载观鸟模组**。无需 VFS 重扫 | 核对插件版本、实载副本、脚本及菜单回执。无法定向切换的部分保留原版，禁止全量重载 |
| 版本化动画 | 用新后缀和字典哈希保留旧版。`hot` 后先由用户重扫 VFS，确认全部新字典已注册，再定向重载插件 | alpha.10 四鸟包应有 18 个字典。检查实际路径和动作所用哈希，缺一项先定位缺口 |
| 仅中远景模型 | 用 `hot-models` 发布独立且完整的变更代际，再由用户重扫 VFS | `check-models` 核对当前 24 个活动文件及贴图服务。遇到 `skipped_loaded` 且无新版绑定记录，保留旧版，待自然释放后再核对 |
| 贴图、骨架、共享表、鸣声、图鉴等 | 逐项确认承载方式和热切接口。嵌入插件的录音随插件更新，独立文件按其提供者验证。无安全接口时保留原资源 | 核对提供者、新旧引用及实际回读。VFS 重扫无法恢复失效的贴图服务 |

以上模式均用 `python -B tools/manage.py <模式> --package $out --runner $runner --game $game`。使用与候选包资源清单兼容的当前检查工具，避免沿用旧包中已知会误报的脚本。只选与改动相符的路径。检查结果分开报告。

- **构建和外置发布**。核对变更清单与发布前一致、保留文件哈希不变、`check` 通过。到这一步只能报告文件状态。
- **当前进程和绑定**。用 `check-hot` 核对正在运行的进程、插件、菜单、字典、模型和当前贴图服务。新版脚本应回报全部 12 张就绪，且每鸟至少有一张身体及一张羽翼读取记录。`check-log` 单独核对当前进程的贴图读取。日志限额造成证据不足时，注明缺哪几项，不能据此判定文件已损坏。
- **实机表现**。按[实机清单](FieldTest.zh-CN.md)检查原始触发序列、相邻动作和自然行为。没有实机证据时说明已验证到哪一步。回退也走相同的所有权、兼容性和热切检查，不整目录覆盖备份。

### 每种新鸟的合入检查单

- [ ] **构建**　`tests/regression.py`、`src/runtime/test.cpp`、`src/runtime/test_plugin.cpp`、`src/runtime/test_wild_sites.cpp` 和 `src/runtime/test_perch.cpp` 覆盖现有物种与新鸟、键冲突、清理和卸载。从成品读取各物种记录，按本次清单计数，不照搬历史数字。
- [ ] **同场外观**　原版麻雀、翠鸟、新鸟同场。分别看 1 倍与 10 倍、近中远距离、正侧背面、雌雄和折翼展翼。无白模、串皮、拉长、脚悬空或旧模型被替换。
- [ ] **行为**　单片段通过后再看连续起降。飞行、栖息、叫声和受惊符合记录表。切换物种、取消异步生成、清除预览不会改变别的鸟。
- [ ] **生成**　分别隔离原生池和栖点抽签进行测试。记录池回读、有效点数、抽签数、返回实体及来源。场内已经有目标鸟和完全没有目标鸟两种情况都测。不能用手动生成证明野外生成。
- [ ] **图鉴**　原版 60 项顺序不变，翠鸟和新鸟可分别发现。照片、标题、简介、语言、存档重载及禁用网格均正常。不要改存档来伪造发现。
- [ ] **发布**　记录游戏、VISE、源码版本、测试地点、异常和复测结果。只发布源码与获授权的素材，保留 [授权说明](../THIRD_PARTY.md)。不提交本机游戏资源、生成的坐标索引、预览、日志、安装包或私人照片。

### 失败时先查什么

| 现象 | 第一处检查 | 进一步区分 |
| --- | --- | --- |
| 提示成功却看不到 | 异步回执的模型、坐标、可见性、alpha、渲染就绪 | 用 **在眼前生成** 排除栖点筛选，再检查 LOD 和流文件主名 |
| 白模或只有一种外观正常 | 本次启动的贴图键注册和实际读取 | 核对带后缀的最终键、kit 选择器、身体和喙内层 |
| 可手动生成，野外一直为零 | 小鸟池的每个新增索引能否返回正确模型 | 再看栖点的水域条件、占用、抽签分母和末项判断 |
| 静止正常，展翼或回程扭曲 | 逐段播放起飞、振翅、降落 | 检查供体骨架、逆绑定矩阵、折翼角和各 LOD 权重 |
| 只有一只新增鸟生效 | 比较合并包中 7 个共享路径的实际记录 | 查第二次构建是否从原版重新覆盖、池容量或单模型过滤 |
| 图鉴有名字但缺卡或缺简介 | 集合、统计、进度网格的数量和顺序 | 分别看标题、简介、图片日志，检查 `--grid` 和缓存 |
