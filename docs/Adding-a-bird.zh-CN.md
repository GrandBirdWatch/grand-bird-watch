# 新增鸟种 SOP

[中文安装说明](../README.zh-CN.md) · [构建与依赖](Development.md) · [翠鸟行为与菜单](Gameplay.md)

## 0.8.0-alpha.8 入口

当前生成四鸟合并包。物种顺序和资源键见 `kingfisher/flock.py`，不要重排已有项。三种新鸟分别在 `species/` 实现外形、材质和动作，保留原生关节命名和旋转约定，各自生成独立的绑定骨架。构建器 `species/build_birds.py` 校验落脚、转动连续性和模型回读。四鸟共 36 个绘制文件、4 个骨架、12 个新增纹理键。昼夜地点索引见 `runtime/WildSites.h`，生成与习性见 `runtime/ResidentSpawn.h` 和 `runtime/Flock.h`。地图与菜单分别在 `runtime/SpawnMap.h` 和 `runtime/DebugMenu.h`。图鉴占第 61–64 项。

[照片及视频参考](MotionReferences.zh-CN.md) · [四鸟验收路线](FieldTest.zh-CN.md)

## 历史算例

本文以 Grand Bird Watch 0.7.0-beta.2 的普通翠鸟实现为例，适用于 GTA VI 单机 1.0.2.1、VISE 0.9.5 和 vicerpf 0.7.0。构建命令在源码仓库根目录执行。未写全的源码路径从 `kingfisher/` 开始。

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

用 [registration.py](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/kingfisher/registration.py) 中的常量对照下表。模型的 32 位 ID、64 位模型名和种群成员键各有用途。**种群成员键**标识一种鸟，**池 ID** 标识一组可选动物，多个成员可以加入同一个池。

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

- **字符串长度**　`registration.replace_exact()` 与 `model/native_bird.py::fragment()` 在定长字段写入名字。逐项比较含后缀和结束符的字节数，过长时缩短内部代号。保留可读的图鉴全名。
- **运行时常量**　检查 `runtime/Kingfisher.cpp`、`DebugScale.h`、`HeronPools.h`、`Locator.h` 的模型判断。把全局单一模型判断改成按物种查找。否则手动生成能成功，自然生成、定位或放大仍可能操作翠鸟。
- **外观标识**　分别计算部件变体、`kit0/kit1/kit2/default` 的 JOAAT，以及每个部件各级细节文件名去扩展名后的 name64。雌雄共用一个物种时，雌鸟 GLB 只用于预览。

<a id="mesh"></a>

## 3. 做模型、骨架和贴图

1. **选模板并留基准。** 由 [model/build_model.py](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/kingfisher/model/build_model.py) 导出原版各部件和带骨架的组合模型。把新鸟的中间文件、预览和缓存分目录。检查 `runtime/assets.py::ensure_sources()` 与 `model/native_bird.py::bake()`，当前两者共享 `build/kingfisher-fish/perch` 下的麻雀栖息姿态。
2. **先校轮廓。** 在 `model/sculpt.py` 和 `model/native_bird.py::study()` 接入新鸟造型。用同一姿态和镜头比较侧面、正面、斜上方及展翼。逐项看头喙交界、眼位、喙角、颈长、翼根、尾长和脚底。翠鸟专用的缩颈、短腿、金属蓝羽和喙色检查要换成新鸟自己的目标。
3. **再校动态。** 沿用模板拓扑时，保持索引、UV、蒙皮权重和关节层级。需要挪动关节时，同步求解局部变换和逆绑定矩阵，在独立 `.zft` 写入。用栖息与振翅两种姿态复核，避免把静止折翼角度烘进网格。以米记录脚底相对实体原点、喙尖相对头骨的偏移，另外验证 10 倍预览。
4. **补齐全部细节级别。** 麻雀模板的 `body / feather / teeth` 各有默认、`+lo`、`+hi`，共 9 个 `.zdd`，另有 1 个 `.zkit` 和 1 个 `.zft`。临时编译可用供体文件名，最终 `mods/stream/<包名>/addon/` 只允许独立名字。检查 4 个外观入口，翠鸟的 default 指向 kit0，kit1 和 kit2 使用雌鸟贴图，body 与 teeth 要配套。
5. **追加贴图。** 使用 [textures.py](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/kingfisher/textures.py) 和 VISE 的 `dgtex.ADD`。当前模板要求 512×512 RGBA、BC7 sRGB、8 级 mip、4096 字节对齐，保留透明通道。源 PNG 名与最终带后缀名分开记录。让 `.zdd`、`.zkit`、材质表和 `.dgtex` 使用同一个最终键。

本地已有 VISE 依赖后，可运行以下只读脚本分配候选贴图名。每个物种都要检查与本次构建其他新增键的冲突。确定后将名字和键固定在物种清单中。

```powershell
@'
import sys
from pathlib import Path
sys.path.insert(0, "kingfisher")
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

以 [build.ps1](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/kingfisher/build.ps1) 为入口。把“读取并校验原版 → 依次追加所有物种 → 统一更新计数与校验值 → 输出一次 → 从成品重读”作为每张共享表的处理顺序。保留原版 SHA-256 和结构检查。游戏升级或供体变更时重新核对布局，不能靠删除断言让构建通过。

### 计数对照

下表的双鸟列假设两种新增鸟都沿用麻雀部件、各有三张独立贴图、都进入小鸟池和图鉴。不同模板按实际清单求和。原版输入列用于校验来源，输出列用于校验成品。

| 检查项 | 原版输入 | 仅翠鸟 | 翠鸟与新鸟 | 负责代码 |
| --- | ---: | ---: | ---: | --- |
| `metapeds.zmt` 模型行 | 2714 | 2715 | 2716 | `registration.py::add_ped` |
| `kitped_definitions.zmt` 已用槽，容量 4096 | 2716 | 2717 | 2718 | `add_kit_definition` |
| 新增网格目录行 / 新增贴图目录行 | 0 / 0 | 3 / 3 | 6 / 6 | `add_asset` |
| 独立模型流文件，不含动画和道具 | 0 | 11 | 22 | `deploy.py`、`check_vfs.cpp` |
| VISE 新增贴图 / 替换贴图 | 0 / 0 | 3 / 0 | 6 / 0 | `textures.py`、`check_vfs.cpp` |
| 小鸟池 `0x77357E99` 成员 | 12 | 13 | 14 | `runtime/HeronPools.h` |
| Birds 集合 / 剧情统计 / 启用网格后的卡片 | 60 | 61 | 62 | `guide.py`、`progress_card.py` |

**模型表。** [registration.py](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/kingfisher/registration.py) 从原版复制一条 384 字节的模型记录。前 24 字节依次为 64 位模型名、两份 32 位 ID、64 位骨架名，偏移 184 为发现名 ID，372 为种群成员键。按新增行数更新数量和容量。当前实现要求末块小于 `0x100000` 字节，翠鸟版块长 1,042,560 字节，按 `(0x100000 - 1 - 1042560) // 384` 还可追加 15 行。这只是单块上限，其他表也要单独检查。

**外观与资源表。** 把写死的 2717 改为原已用数加新增槽数。按 `kit_slot()` 的线性探测规则找槽，修改 [verify_registration.py](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/kingfisher/verify_registration.py) 中假设首选槽必为空的检查。按物种校验 kit、骨架和 LOD 引用。保留所有原始字节及已有选择器，最后统一 `seal()`。当前 `len(outputs) == 15` 只覆盖 4 张共享表和 11 个翠鸟文件。双鸟同模板合并时应为 26。

**安装与验证。** [deploy.py](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/kingfisher/deploy.py) 的 `MODEL_FILES / FILES`、[manage.py](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/kingfisher/manage.py) 的 `STREAM / CORE / GRID / ALL` 和 [check_vfs.cpp](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/kingfisher/check_vfs.cpp) 都要覆盖整个包。检查器目前只读 `textures/Kingfisher`、筛选 `crb_kingfisher_`。扩展后逐个校验文件、键、VFS 路径及无重名的流文件主名。检查 6 个共享挂载路径和可选图鉴数据集，禁止挂载整张种群表，禁止提交包含原版麻雀主名的覆盖资源。

<a id="spawn"></a>

## 5. 让鸟真正出现在野外

分开验证三个来源。能在菜单生成，只证明指定模型能被创建。

| 来源 | 实施方式 | 通过条件 |
| --- | --- | --- |
| 原生种群 | 在 [HeronPools.h](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/kingfisher/runtime/HeronPools.h) 按生境选择池，复制相容成员并写入独立成员键。保留原始权重和顺序，麻雀专用洗浴池 `0x49043F5B` 保持原样 | 用 `GET_NUM_MODELS_IN_POPULATION_SET` 读数量，再用 `GET_PED_MODEL_NAME_IN_POPULATION_SET` 按索引逐个核对 64 位模型值 |
| 模组栖点生成 | [Habitat.h](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/kingfisher/runtime/Habitat.h) 决定候选区域和抽签，[Shore.h](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/kingfisher/runtime/Shore.h) 提供点位，`LowFlight.h` 跟踪归属 | 记录候选、抽签、排队、成功实体和存活数。两种鸟不能抢同一个落脚点 |
| 调试鸟 | `DebugMenu.h` 选择目标物种，`Kingfisher.cpp` 排队，异步回传后验证句柄和模型 | 手动、捕猎和动画预览鸟不计入野生数量，刷新后仍可单独移除 |

### 必改的单鸟假设

- **成员数正确但模型返回 0。** 检查 [HeronPools.h](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/kingfisher/runtime/HeronPools.h) 的 `BirdDefinition`。当前只为一个缺失键提供定义。多鸟共用一个按键查找的注册入口，优先保留已有定义，逐种核对供体与模型。原生回读失败时放弃本轮发布，恢复自己仍持有的变更。
- **两个物种进同一湿地池。** 湿地池最多有 6 个原始成员，小鸟池有 12 个，`Copy::members[13]` 给小鸟池只留了一个空位。改为按原成员和实际新增成员总数分配，发布前校验容量。同步调整 `prepare / install / intact`、`Habitat::sample` 的 `count > 7` 和末项匹配逻辑。按实际成员键找索引，两个物种不可能同时位于末项。不要让两份插件各自交换同一张表。
- **生境不同。** 翠鸟的 7,946 个水边点和 2,698 个高点来自 [perch_sites.py](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/kingfisher/perch_sites.py)。原生点给出活动与坐标，不保证一定有树枝。林鸟、地栖鸟需另定地形和场景条件，并同步改 `Shore.h` 的静态计数、`waterCount` 条件、地图及测试。避免给所有鸟套用水面、鹭群和捕鱼条件。
- **概率与计数。** 开启 Auto Perch Scan 后（默认关闭），每 4.5 秒扫描 120 米，区域间距 28 米，默认倍率 3x。栖点抽签概率为 `min(倍率 / 当前池成员数, 1)`。例如池从 7 增至 8，3x 从 42.9% 降到 37.5%，7x 也只到 87.5%。同步修改菜单说明和测试。给各物种定义竞争规则，分开统计本轮 `Bird Refill` 与当前野生存活数。原生引擎抽取另有权重。

<a id="behavior"></a>

## 6. 接入行为、动画、鸣声和菜单

1. **独立控制。** 给每只受控鸟保存物种、实体句柄、生成来源、栖点、当前动作和时间。先验证栖息 → 起飞 → 飞行 → 降落 → 栖息，再按生态增加觅食。翠鸟的 `Watch.h`、`TestFishing.h`、`Feeding.h`、`FlightSheen.h` 和虎鲨道具只适用于对应行为。新鸟没有捕鱼需求时跳过整条链。鱼使用独立的 `gbw_kingfisher_prey.zdr` 和 `.ztyp`，不要占用原版道具槽位。
2. **逐段看骨架。** [catalog.py](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/kingfisher/runtime/catalog.py) 在构建时读取本机麻雀动画，当前有 81 个鸟用片段和 3 个翠鸟片段。更换模板时重新索引并过滤人类骨架。用 `更多通用动作 → 选择动作 → 动作编号 → 播放所选动作一次` 以原速看单段。预览鸟关闭 AI，离地 2 米，播一次定格。检查翼根、手腕、脚、头颈和喙。先点 `清除所有测试鸟` 再热加载。
3. **校准实际行为。** [Clips.h](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/kingfisher/runtime/Clips.h) 分开处理动画和路线时钟。翠鸟振翅 4 倍速，起飞和降落使用截取片段，喂食另有计时。新鸟据参考视频设定翼频、过渡和停顿。分别测试着陆、受惊、任务中断、濒死及引擎接管物理。叼物的鸟还要重新测量咬合点和脚底支点。
4. **使用可分发的野外录音。** 在 `runtime/call.py`、`Call.h` 和 `Kingfisher.cpp` 的 `Whistle` 分别处理音频、混音和触发条件。记录物种、录音者、来源、授权、截取区间和处理方式。区分 Call 和 Sing，检查飞行、栖息、受惊、捕食时的触发与静音。更新 `.gitignore` 白名单、署名、打包和测试。
5. **调试入口用英文。** 建议增加 `Species` 选择器。让生成、定位、预览、倍率和计数都显示或绑定所选物种。检查地图事件 `kingfisher:perches` 的发送与接收端，防止地图和图标串种。菜单回调只传请求，由游戏脚本线程处理实体。

<a id="guide"></a>

## 7. 图鉴、照片和双语简介

1. [guide.py](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/kingfisher/guide.py) 从原版 60 项读取 Birds 顺序，追加所有物种的发现名。以同序哈希更新剧情统计，检查第 22 块的引用和第 46 块的实际数组。保留翠鸟第 61 项，新鸟第 62 项。沿引用回读数量、容量和内容，旧数组残留不能作为验证依据。
2. [progress_card.py](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/kingfisher/progress_card.py) 在一次构建中插入所有新卡片。锁定和解锁面板用同一发现名。保留当前网格映射的文件主名 `progressdataset_core_kf_w94sfza`，只输出一份合并数据集。检查 Birds 的末尾和紧邻的下一个分类，确认无错位后再更新成品摘要。不得覆盖整个 `ui_content.rpf`。
3. 通过 `Kingfisher.cpp::DiscoveryName` 注册标题，通过 [KingfisherGrid.luau](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/kingfisher/KingfisherGrid.luau) 注册独立简介和本地图片。照片用新键和单独路径，支持缺图时显示文字。检查简中与英文、发现前后、雌雄共用、原有卡片未变。当前 `--grid` 只控制可选网格，集合与统计随核心包安装。

<a id="qa"></a>

## 8. 构建、安装和验收

**先跑翠鸟基线，再用同一套检查跑合并包。** 下列命令对应已存在的脚本。完成扩展前，运行它们只会构建翠鸟。环境要求及首次安装见 [README](../README.zh-CN.md)。每次构建使用全新输出目录。构建中途失败时，先检查上方第一个报错。换输出目录不会清除 `build/` 的共享缓存。

```powershell
$out = Join-Path $PWD ("dist/birds-" + (Get-Date -Format 'yyyyMMdd-HHmmss'))
python -B -m unittest discover -s tests -v
if ($LASTEXITCODE) { throw 'Source checks failed' }
.\Setup.ps1 -Game $game -Vicerpf $tool -Names $names -Output $out -BuildOnly
python -B "$out/manage.py" doctor --runner $runner --game $game --grid
```

`doctor` 面向空白测试启动器。全程只读游戏原文件。兼容性检查未通过时保留已有安装，不直接覆盖。

| 改动 | 如何应用 | 如何确认 |
| --- | --- | --- |
| 模组插件、脚本、版本化动画 | 确认当前版本有定向重载入口。新包执行 `hot` 后先用 VISE VFS 的 **Rescan mods/ & mods/stream/**，再用 **Grand Bird Watch → Reload GBW Only**。脚本由监视器处理 | `check-hot` 核对当前进程、字典、模型、贴图提供者和插件版本。全量重载会影响其他插件和贴图 |
| 中远景模型 | 用 `hot-models` 独立发布全部 24 个文件，保留原有文件，再用 VFS 重扫 | `check-models` 要求 24 个文件均有注册或切换记录。已驻留且被跳过的文件需等自然卸载再重扫 |
| 模型、共享表、贴图和图鉴 | 先设计独立资源和实时切换接口，确认旧版能继续使用。没有安全接口时保留现有内容 | `check-log` 可检查贴图读取。实际效果还需在画面中验证 |

所有更新都应支持游戏运行中切换。新增动画版本用独立的名字和字典哈希，清单同时记录仍在使用的旧版。VISE 启动时建立贴图池，VFS 重扫无法证明已经缓存的表或贴图发生变化。

### 每种新鸟的合入检查单

- [ ] **构建**　`tests/test_source.py`、`tests/test_install.py`、`runtime/test.cpp`、`test_plugin.cpp` 和 `test_perch.cpp` 覆盖原版、仅翠鸟、双鸟共存、键冲突和卸载。验证器从成品读取每个物种的数据，按第 4 节对数。
- [ ] **同场外观**　原版麻雀、翠鸟、新鸟同场。分别看 1 倍与 10 倍、近中远距离、正侧背面、雌雄和折翼展翼。无白模、串皮、拉长、脚悬空或旧模型被替换。
- [ ] **行为**　单片段通过后再看连续起降。飞行、栖息、叫声和受惊符合记录表。切换物种、取消异步生成、清除预览不会改变别的鸟。
- [ ] **生成**　分别隔离原生池和栖点抽签进行测试。记录池回读、有效点数、抽签数、返回实体及来源。场内已经有目标鸟和完全没有目标鸟两种情况都测。不能用手动生成证明野外生成。
- [ ] **图鉴**　原版 60 项顺序不变，翠鸟和新鸟可分别发现。照片、标题、简介、语言、存档重载及禁用网格均正常。不要改存档来伪造发现。
- [ ] **发布**　记录游戏、VISE、源码版本、测试地点、异常和复测结果。只发布源码与获授权的素材，保留 [授权说明](../THIRD_PARTY.md)。不提交本机游戏资源、生成的坐标索引、预览、日志、安装包或私人照片。

### 失败时先查什么

| 现象 | 第一处检查 | 进一步区分 |
| --- | --- | --- |
| 提示成功却看不到 | 异步回执的模型、坐标、可见性、alpha、渲染就绪 | 用 **Spawn in View** 排除栖点筛选，再检查 LOD 和流文件主名 |
| 白模或只有一种外观正常 | 本次启动的贴图键注册和实际读取 | 核对带后缀的最终键、kit 选择器、身体和喙内层 |
| 可手动生成，野外一直为零 | 小鸟池的每个新增索引能否返回正确模型 | 再看栖点的水域条件、占用、抽签分母和末项判断 |
| 静止正常，展翼或回程扭曲 | 逐段播放起飞、振翅、降落 | 检查供体骨架、逆绑定矩阵、折翼角和各 LOD 权重 |
| 只有一只新增鸟生效 | 比较合并包中 7 个共享路径的实际记录 | 查第二次构建是否从原版重新覆盖、池容量或单模型过滤 |
| 图鉴有名字但缺卡或缺简介 | 集合、统计、进度网格的数量和顺序 | 分别看标题、简介、图片日志，检查 `--grid` 和缓存 |
