# Grand Bird Watch · 0.7.0-beta.2

[English](README.md) · [下载](https://github.com/GrandBirdWatch/grand-bird-watch/releases/latest) · [安装](#安装)

![Grand Bird Watch 海报，两只乌鸫争抢蚯蚓，翠鸟叼鱼出水](docs/art/grand-bird-watch-poster-v3.png)

**Grand Bird Watch** 是 GTA VI 故事模式的观鸟模组。首个实装鸟种是**普通翠鸟**。海报中的其他鸟种是项目插画。

## 安装

**运行环境** · Windows x64、GTA VI **1.0.2.1** 故事模式、外置 VODKA 和 **VISE 0.9.5 及以上**。[VODKA](https://github.com/skuza-oss/vodka) · [VISE Windows Runner Bundle](https://github.com/letilav0/VISE/releases/latest)

### 推荐 · 完整离线安装包

1. 获取完整的 **Offline-Setup.zip**，解压到游戏目录之外。
2. 退出 GTA VI 和 VODKA，双击 **Install Grand Bird Watch.cmd**。如果出现提示，选择含有 `vodka.exe` 的目录。

完整包内已带齐安装所需文件。目前公开 Release 提供源码 ZIP 和独立安装器。[GitHub Releases](https://github.com/GrandBirdWatch/grand-bird-watch/releases/latest) · [生成完整离线包](docs/Development.md#offline-windows-installer)

安装会检查 VISE 依赖，所有文件都写入外置启动器目录，游戏原文件保持原样。

## 正常游玩

沿河湾、湖岸和湿地找。听到急促的短哨时，留意贴水飞过的蓝色小鸟，尤其是大白鹭和彩鹮觅食的岸线。

翠鸟会悬停、俯冲捕鱼，再叼着鱼回到枝头，把鱼敲晕后从鱼头吞下。雄鸟的喙通体深色，雌鸟下喙呈橙色。飞行叫声和枝头鸣唱都来自野外录音。

安装可选图鉴卡后，发现任一只普通翠鸟，就能在 **进度 → 动物 → 鸟类** 查看照片和简介。[游玩指南](docs/Gameplay.md)

## 调试菜单

打开 **F4 → Extensions & Custom Menus → Grand Bird Watch**。

| 菜单项 | 用途 |
| --- | --- |
| **Find Kingfisher** | 标记附近的翠鸟。**Wild KF (120 m)** 显示附近的野生翠鸟数量。 |
| **Spawn Kingfisher** | 在镜头内的空闲栖点生成一只朝向你的翠鸟。 |
| **Test Fishing** | 从水边栖点起飞捕鱼，再回到同一处枝头。 |
| **Animation Preview** | 选动作和变体编号，点 **Play Once** 播放一遍。 |
| **Refresh Nearby Birds** | 刷新附近 120 米内的环境鸟。**Bird Refill** 显示这一轮刷出了多少只翠鸟。模组栖点生成的 **Spawn Rate** 默认 **3x**。 |
| **Perch Map** | 在暂停地图上查看附近的原生栖点，默认关闭。 |

当前源码还提供 **More Tools → Auto Perch Scan**，默认关闭。原生自然生成和手动刷新照常运行。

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

本项目为非官方模组。原创代码采用 GPL-3.0-only，野外录音采用 CC BY-SA 4.0。[许可证](LICENSE) · [录音与依赖署名](THIRD_PARTY.md)

[发布说明](docs/releases/v0.7.0-beta.2.md) · [开发指南](docs/Development.md) · [新增鸟种 SOP](docs/Adding-a-bird.zh-CN.md)
