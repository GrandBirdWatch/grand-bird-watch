# Grand Bird Watch · 0.7.0-beta.1

[English](README.md)

**Grand Bird Watch** 是 GTA VI 故事模式的观鸟项目。你可以在野外寻找新增鸟种、观察它们的行为，并在游戏图鉴里发现它们。后续会继续加入更多鸟类。

## 已实装鸟种 · 普通翠鸟

**普通翠鸟（*Alcedo atthis*）**是首个实装鸟种。你可以看到它贴水疾飞，在水面上悬停，再扎进水里叼鱼回枝头。

- **野外观鸟。** 沿河湾、湖岸和湿地找，尤其留意大白鹭和彩鹮出没的地方。飞行时的短哨和停在枝头时的鸣唱都取自野外录音。
- **完整的捕鱼动作。** 翠鸟会衔着还在挣扎的鱼飞回枝头，把鱼敲晕，再从鱼头吞下。
- **雌雄两种外观，共用一张图鉴卡。** 雄鸟的喙通体深色，雌鸟下喙呈橙色。安装可选卡片后，发现其中一种即可在 **进度 → 动物 → 鸟类** 查看照片和简介。

**适用版本**为 Windows x64 上的 GTA VI **1.0.2.1** 单机故事模式，使用游戏目录之外的 **VODKA** 启动器和 **VISE 0.9.5 / 0.9.7**。安装器会用你本机的游戏构建资源。 [VODKA](https://github.com/skuza-oss/vodka) · [VISE 0.9.5](https://github.com/letilav0/VISE/releases/tag/v0.9.5) · [VISE 0.9.7](https://github.com/letilav0/VISE/releases/tag/v0.9.7)

## 安装

如果手上已有准备好的本地安装 ZIP，解压到游戏目录之外，关闭 VODKA，再双击 **Install Grand Bird Watch.cmd**。下面是从源码安装的步骤。 [离线安装包说明](docs/Development.md#offline-windows-installer)

1. 在 VODKA 中装好 **VISE 0.9.5 / 0.9.7 Windows Runner Bundle**。启用 Menu、VFS、Luau、标准脚本库和 `vise-textures.asi`。停用 `texswap.asi`，避免贴图冲突。
2. 准备 **PowerShell 7**、**Python 3.11 或 3.12 x64**、**vicerpf 0.7.0** 及其配套的 `names.txt`。 [PowerShell](https://github.com/PowerShell/PowerShell/releases) · [Python](https://www.python.org/downloads/) · [vicerpf](https://github.com/0x000NULL/vicerpf/releases/tag/v0.7.0)
3. 关闭游戏和 VODKA。把源码下载或克隆到游戏目录之外。在含有 `Setup.ps1` 的目录打开 PowerShell 7，先填启动器路径，检查底层组件。

```powershell
$runner = 'D:\VODKA'
python -B .\kingfisher\manage.py check-deps --runner $runner
```

路径选到含 `vodka.exe` 的目录。检查会列出缺失或停用的 VISE 组件和贴图冲突，已装过翠鸟也可以单独运行。

4. 改好下面的游戏和工具路径，再执行安装。安装器会在下载依赖和构建前重新检查启动器。

```powershell
.\Setup.ps1 -Game 'D:\Games\GTA VI' -Runner $runner -Vicerpf 'D:\Tools\vicerpf.exe' -Names 'D:\Tools\names.txt' -Grid
```

**`-Grid`** 用于安装进度图鉴卡。首次构建会下载依赖，可能需要几 GB 临时空间。安装器写入源码和外置启动器目录。启动器里的 `data/ttdb` 可能指向原版贴图库，请将它视为只读。

## 正常游玩

1. 进入故事模式，沿河湾或湖岸走。听见几声急促的哨音，就往水面上方找蓝色的鸟。
2. 看它停在哪根低枝上，留一点距离。侧面容易看清喙色，也能看到它低头盯水、起飞和俯冲。
3. 按游戏原有方式发现翠鸟。装了图鉴卡的话，打开 **进度 → 动物 → 鸟类**，翠鸟在第 **61** 项。

## F4 调试菜单

打开 **F4 → Extensions & Custom Menus → Grand Bird Watch**。

| 想做什么 | 怎么操作 |
| --- | --- |
| 找附近的翠鸟 | 用 **Wild KF (120 m)** 看野生数量，选 **Find Kingfisher** 标记一只。 |
| 在地图上找栖点 | **Perch Map** 默认 **Off**。选 **Elevated** 或 **All**，再打开暂停地图看标记。 |
| 生成一只鸟 | 将镜头对准 120 米内的空闲栖点，选 **Spawn Kingfisher**。也可用 **More Tools → Spawn in View** 在镜头前生成。**Toggle 10x Size** 对接下来生成的鸟生效。 |
| 看一遍捕鱼 | 把水边栖点放进画面，选 **Test Fishing**。翠鸟会回到原栖点。再点一次可重演，用 **Stop Test** 结束。 |
| 单独看一个动作 | 打开 **Animation Preview**，选 **Animation** 和 **Variant** 编号，再选 **Play Once**。预览鸟固定在离地 2 米处，关闭 AI，播完保持末帧。用 **Remove Preview** 移除。 |
| 测试自然生成 | **Spawn Rate** 默认 **3x**。**Refresh Nearby Birds** 会刷新附近 120 米内的环境鸟，包括其他鸟种。 |

## 首个 Beta

- **野外观鸟**支持水边栖点自然生成，倍率默认 3x，调试地图标记默认关闭。
- **动作预览**可单独播放 84 个片段。
- 起飞、加速、振翅、滑翔、降落和栖息待机接入了麻雀的原版动作。引擎允许时也会播放原版濒死动作。

[Beta 发布说明](docs/releases/v0.7.0-beta.1.md)

## 更新或卸载

- **更新。** 将新版构建到新目录。若新包构建在 `dist/next`，兼容的插件或脚本改动可用 `python dist/next/manage.py update --runner $runner` 安装，ASI 改动再用 VISE 的 **Reload Eligible Plugins** 生效。模型、增量贴图或共享表变动需要关闭游戏和启动器后重装。 [更新指南](docs/Development.md#integrating-with-a-runner)
- **卸载。** 关闭游戏和启动器，在源码目录运行 `python dist/Kingfisher/manage.py remove --runner $runner`。保留启动器里的 `Kingfisher-local.json`，卸载器靠它核对文件。

## 反馈

反馈时请附上游戏和模组版本、发生问题的地点或菜单操作，以及启动器 `vise.log` 里的 Kingfisher 和 VISE 相关日志。 [游戏内行为说明](docs/Gameplay.md)

## 源码、许可与署名

这是非官方模组。原创代码采用 GPL-3.0-only，分发许可涵盖的程序时须提供对应源码。两段野外录音采用 CC BY-SA 4.0。 [许可证](LICENSE) · [录音与依赖署名](THIRD_PARTY.md)

[开发指南](docs/Development.md) · [新增鸟种 SOP](docs/Adding-a-bird.zh-CN.md)
