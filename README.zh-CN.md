# Grand Bird Watch · 0.8.0-alpha.9

[English](README.md) · [下载](https://github.com/GrandBirdWatch/grand-bird-watch/releases/latest) · [安装](#安装)

![Grand Bird Watch 海报，两只乌鸫争抢蚯蚓，翠鸟叼鱼出水](docs/art/grand-bird-watch-poster-v3.png)

**Grand Bird Watch** 是 GTA VI 故事模式的观鸟模组。本地测试版包含**普通翠鸟、夜鹭、乌鸫和普通夜鹰**。本次更新采用版本化动作字典，保留正在使用的旧字典。原版游戏目录只读。

## 安装

**运行环境** · Windows x64、GTA VI **1.0.2.1** 故事模式、外置 VODKA 和 **VISE 0.9.5 及以上**。[VODKA](https://github.com/skuza-oss/vodka) · [VISE Windows Runner Bundle](https://github.com/letilav0/VISE/releases/latest)

### 四鸟版热更新

从 alpha.8 更新到 alpha.9 仅涉及插件和独立的贴图脚本。运行 `manage.py hot` 并指定加载器和游戏路径后，在 **Grand Bird Watch → 只重载观鸟模组** 切换。VISE 自动监视脚本，这次无需重扫模型。**羽色贴图** 显示所选鸟种的两张身体贴图和一张羽翼贴图是否已加载。服务断开时只显示上次的计数，尚未载入的图无法从失效的服务补取。

1. 只更新模型时，在新包中运行 `python -B manage.py hot-models --runner D:\VODKA --game "D:\Games\GTA VI"`，替换为本机路径。旧模型和当前插件保持不变。已有定向重载入口时才用 `hot` 更新插件。
2. 移除预览并结束测试，进入 **F4 → Extensions & Custom Menus → VISE VFS (mods/ & stream/) → Rescan mods/ & mods/stream/**。仍在内存里的模型会暂时沿用旧版，离开鸟群等模型自然卸载后可再重扫。
3. 运行 `python -B manage.py check-models --runner D:\VODKA --game "D:\Games\GTA VI"`，核对当前进程、24 个中远景模型和贴图提供者。插件更新用 **Grand Bird Watch → Reload GBW Only (alpha.6) / 只重载观鸟模组 (alpha.7)**，再用 `check-hot` 核对插件版本和 11 个动作字典。
4. 全量重载可能断开贴图，导致鸟变白。旧版菜单没有定向重载且插件监视关闭时，保留当前插件。单独重扫模型不会更新调试菜单或动作控制。

## 正常游玩

沿河湾、湖岸和湿地找。听到急促的短哨时，留意贴水飞过的蓝色小鸟，尤其是大白鹭和彩鹮觅食的岸线。

翠鸟白天在枝头俯视水面，近水且航路畅通时多直接扑水，也会先悬停再俯冲。叼鱼回枝后将鱼敲晕、从鱼头吞下，随后有机会沿岸换枝。18:00 后停止发起新一轮捕猎，已叼到的鱼会吃完。雄鸟的喙通体深色，雌鸟下喙呈橙色。飞行叫声和枝头鸣唱都来自野外录音。

白天（06:00–18:00）到干地找乌鸫。它会低头翘尾急走，停稳再抬头张望，间或俯身拔出蚯蚓并吞下。晨昏更常上枝鸣唱，入夜回枝休息。鸣唱和受惊起飞用薄顺奇在上海录制的[本种鸣唱](https://xeno-canto.org/1180530)和[警戒声](https://xeno-canto.org/1136970)。白天在湿地附近的高栖点找夜鹭，入夜后看浅水边。它大部分时间收颈发呆，偶尔才俯身出击，出击时不生成鱼。

普通夜鹰白天在树枝或隐蔽干地闭眼伏睡，脚收进腹羽。天黑后在开阔地边缘短飞，交替拍翼、滑翔、下探，再落回原处或换点。黄昏和拂晓叫得较密，深夜间隔更长。夜间间歇远鸣时头背保持平稳，白喉随声鼓动。耳机里能听出声音方位，最远 250 米淡出。附近没有夜鹰实体时，95–230 米外的栖点也可传来叫声。夜鸣取自赵天天在南京录制的[野外实录 XC815589](https://xeno-canto.org/815589)。

安装可选图鉴后，在 **进度 → 动物 → 鸟类** 查看第 61–64 项。[游玩指南](docs/Gameplay.md)

## 调试菜单

打开 **F4 → Extensions & Custom Menus → Grand Bird Watch**。

**点动作就能看，不用先生成鸟。** 每次播放、重播、试听或固定生成前，模组都会清除四个物种的测试鸟、测试鱼虫和待生成的测试任务，保留野生鸟。连点时只执行最后选择的动作。清理超时会取消播放。试听只播录音。

| 菜单项 | 用途 |
| --- | --- |
| **选择鸟种** | 专属动作紧跟在鸟种下面。切换鸟种只关闭当前预览。 |
| **夜鹰闭眼睡觉 / 夜鹰张嘴鸣叫 / 夜鹰展翅** | 分别观察伏睡、伴随录音的喉部与张嘴动作、短暂提翼。 |
| **乌鸫快走急停 / 乌鸫拔出并吞下蚯蚓** | 在平地看三段走停。接着点拔虫，新鸟从走停终点开始。 |
| **乌鸫抬头鸣唱 / 试听乌鸫警戒声** | 4.9 秒鸣唱带动作。1.7 秒四声警戒只播放录音。 |
| **夜鹭静立观望 / 夜鹭伸颈捕鱼** | 观察十秒静立与伸颈出击。 |
| **翠鸟俯冲捕鱼并返回 / 翠鸟飞上附近树枝** | 在水边测试捕食，或在镜头前生成翠鸟寻找栖枝。 |
| **清除所有测试鸟** | 在任意物种页执行全清，取消尚未完成的测试。 |
| **观察角度 / 更多通用动作** | 切换五个角度，选择动作和编号，点 **播放所选动作一次**。翠鸟捕鱼的三个分段各有按钮。 |
| **生成方式** | 默认 **按自然习性活动**。**固定原地** 保持脚下位置，每次动作换一只新鸟，播完定格。 |
| **在眼前生成 / 在附近栖息地生成** | 自然模式可放多只用于对照。翠鸟在栖枝生成。 |
| **查找一次（120 米）** | 默认不查找。每点一次查一次，最多跟踪 60 秒。丢失或超时后不会重搜。 |
| **地图显示全部生成点** | 默认关。绿点是休息点或高栖枝。黄点是活动点或其他岸边点。暂停地图每页显示 24 个精确位置，按导航点或玩家距离排列。 |
| **野外自然生成** | 控制夜鹭、乌鸫、夜鹰后续的自然生成，默认开。 |
| **刷新附近野生鸟 / 野生翠鸟出现频率** | 手动刷新 120 米内的环境鸟。栖枝生成频率默认 3 倍。 |

[实机验收路线](docs/FieldTest.zh-CN.md) · [体态及动作参考](docs/MotionReferences.zh-CN.md)

翠鸟页还提供 **更多翠鸟工具 → 自动搜索栖枝**，默认关闭。原生自然生成和手动刷新照常运行。

## 从源码构建

<details>
<summary>展开工具与安装命令</summary>

下载 **源码 ZIP**，解压到游戏目录之外。[GitHub Releases](https://github.com/GrandBirdWatch/grand-bird-watch/releases/latest)

准备 PowerShell **7.2+**、Python **3.11 或 3.12 x64**、**vicerpf 0.7.0** 和配套的 `names.txt`。[PowerShell](https://github.com/PowerShell/PowerShell/releases) · [Python](https://www.python.org/downloads/windows/) · [vicerpf](https://github.com/0x000NULL/vicerpf/releases/tag/v0.7.0)

在 VISE 中启用 Menu、VFS、Luau、随附的脚本库和 `vise-textures.asi`，停用 `texswap.asi`。安装脚本会先检查这些依赖。

在源码解压目录打开 PowerShell，把下面的路径改成你的实际位置后运行。

```powershell
.\Setup.ps1 -Game 'D:\Games\GTA VI' -Runner 'D:\VODKA' -Vicerpf 'D:\Tools\vicerpf.exe' -Names 'D:\Tools\names.txt' -Grid
```

`-Grid` 用于安装图鉴卡。只想生成本地模组包时，使用 `-BuildOnly`。[构建、更新与卸载指南](docs/Development.md)

</details>

## 项目资料

本项目为非官方模组。原创代码采用 GPL-3.0-only，翠鸟录音采用 CC BY-SA 4.0，乌鸫和夜鹰录音采用 CC BY-NC-SA 4.0，限非商业使用。[许可证](LICENSE) · [录音与依赖署名](THIRD_PARTY.md)

[发布说明](docs/releases/v0.7.0-beta.2.md) · [开发指南](docs/Development.md) · [新增鸟种 SOP](docs/Adding-a-bird.zh-CN.md)
