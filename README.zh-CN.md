# Grand Bird Watch · 0.8.0-alpha.13

[English](README.md) · [本版更新](docs/releases/v0.8.0-alpha.13.md) · [发布页](https://github.com/GrandBirdWatch/grand-bird-watch/releases) · [安装与更新](#安装与更新)

**Grand Bird Watch** 给 GTA VI 故事模式带来四种野鸟和一款游戏内的观鸟应用。听见一声短哨，打开手机上的 **听声辨鸟**，就能沿着最后的鸣叫点去河边找那只翠鸟。

![翠鸟叼鱼出水，两只乌鸫在岸边争抢一条蚯蚓](docs/art/grand-bird-watch-poster-v3.png)

## 去哪儿找鸟

第一次出门，白天沿河岸走，天黑后再回到同一片湿地。白天盯着水面的低枝，晚上看浅滩和林边的空地。

| 鸟种 | 时间和地点 | 辨认线索 |
| --- | --- | --- |
| **普通翠鸟** | 06:00–18:00，河湾、湖岸的低枝 | 蓝影贴水而过。捕到鱼后会飞回枝头，把鱼敲晕，再从头部开始吞。 |
| **夜鹭** | 白天在湿地高处休息，入夜后到浅水边 | 缩着脖子站很久，出击时突然伸颈。 |
| **乌鸫** | 08:00–16:00 多看干燥的地面，清晨和傍晚留意树枝 | 低头快走几步，急停抬头，有时会从土里拔出蚯蚓。 |
| **普通夜鹰** | 黄昏到拂晓，林缘或空地上方 | 短飞、滑翔，再折回枝头。鸣叫时喉部的白斑会随声音起伏。 |

启用可选图鉴后，在 **进度 → 动物 → 鸟类** 查看第 61–64 项，顺序与上表一致。听声记录与图鉴发现进度分开保存。

## 手机听声辨鸟

在游戏手机桌面打开**乌鸫图标**。应用会找回打开前 **10 秒**内捕捉到的鸣声。同一只鸟只占一行，列表按最后鸣叫时间排序。最多保留 **30 条**，满了就替换最早鸣叫且未被追踪的那一条。收起手机或鸟停止鸣叫后，记录依然保留。

上下移动光标，雷达会临时标出鸣叫点。按确认键切换列表和详情，按返回键逐级回到手机桌面。退出应用会清除临时标记。想收起手机继续找，就看右下角的原生提示，在列表或详情按 **△**（Xbox **Y**）。键盘和自定义映射以游戏显示为准。

| 右下角提示 | 什么时候能用 | 地图上的小鸟头像 |
| --- | --- | --- |
| **静态追踪 · 鸣叫点** | 听到一声，或只有保存的坐标 | 停在最后鸣叫处。同一只鸟再叫时才移到新地点。 |
| **动态追踪 · 实时位置** | 同一只鸟叫过两声，且仍能定位 | 在大地图和小地图上跟着鸟移动。 |

- **切换或停止**　在另一行按 △ 切换目标，在当前目标上按 △ 停止。已经静态追踪时，第二声只更新位置。想跟着鸟走，先按 △ 停止，再按一次开始动态追踪。
- **近距离观察**　离目标鸟 30 米内，开启 Focus 可以看到青色高亮。两种追踪都限 3 分钟、300 米。到达静态点 8 米内停留 3 秒即结束。动态目标死亡或失联 5 秒也会结束。
- **管理记录**　手动停止会移除标记并保留记录。要删除全部记录，在列表按 **X / 空格**，松开后再确认。图鉴进度不受影响。

### 听见了，为什么没出现在列表里？

应用根据游戏的鸣声事件和鸟类动作推断声源，不使用麦克风。它能识别原版图鉴里的 60 种鸟、上面的四种鸟和部分图鉴外鸟类。环境音可能没有对应的鸟，动作也可能被误判。有的远鸣只有地点，因此只能静态追踪。

听声半径默认 **250 米**。需要调整时，进入 **F4 → Extensions & Custom Menus → Grand Bird Watch → 手机 APP**，可选 25–500 米。扩大听声半径不会改变追踪的 300 米上限。

手机、地图、图鉴文字和菜单跟随游戏的 13 种文本语言。调试菜单的另外三个入口是**鸟类调试**、**生境地图**和**模组维护**。VISE 字库缺字时，菜单会改用可显示的词语或语言。手机和图鉴保留原鸟名。

## 安装与更新

这是面向 **Windows x64、GTA VI 1.0.2.1 故事模式**的预发布源码。标准版支持外置 [VODKA](https://github.com/skuza-oss/vodka) 配合 VISE 0.9.5 及以上。原生 LMB 0.9.1 适配目标为 [VISE 1.1.0](https://github.com/letilav0/VISE/releases/tag/v1.1.0)，目前验证范围是模拟宿主。Tequila Native 使用单独的适配包，标准更新工具不适用于该目录。

| 需要什么 | 选择哪个文件 |
| --- | --- |
| 首次构建四鸟版 | 在[发布页](https://github.com/GrandBirdWatch/grand-bird-watch/releases)核对版本号，选择 `Grand-Bird-Watch-0.8.0-alpha.13-source.zip`。旧版 0.7 只有翠鸟。 |
| 已在本机生成模组包 | 可选 `Grand-Bird-Watch-0.8.0-alpha.13-Windows-Launcher.zip` 安装工具。它自带 Python，需另行提供本机构建的资源包。 |
| 检查下载文件 | 用同一版的 `SHA256SUMS.txt` 核对两个 ZIP。 |

### 从源码构建

将源码解压到游戏目录之外。准备 [PowerShell 7.2+](https://github.com/PowerShell/PowerShell/releases)、[Python 3.11 或 3.12 x64](https://www.python.org/downloads/windows/) 和 [vicerpf 0.7.0](https://github.com/0x000NULL/vicerpf/releases/tag/v0.7.0)。在含有 `Setup.ps1` 的源码根目录打开 PowerShell，替换示例路径。已有 [vicerpf 生成的名称表](docs/Development.md#model-names)可跳过第一行。

```powershell
& 'D:\Tools\vicerpf.exe' names build 'D:\Games\GTA VI' --names 'D:\Tools\names.txt'
.\Setup.ps1 -BuildOnly -Game 'D:\Games\GTA VI' -Vicerpf 'D:\Tools\vicerpf.exe' -Names 'D:\Tools\names.txt'
```

这一步只读游戏文件，在 `dist/Grand-Bird-Watch` 生成本地包。如果已有同名目录，用 `-Output` 选择新目录。初次接入先按[加载器接入指南](docs/Development.md#integrating-with-a-runner)检查依赖和文件冲突。

**已有四鸟版**请保留外置目录里的安装收据，按[热更新与复核](docs/Adding-a-bird.zh-CN.md#qa)使用新包的 `hot` 和 `check-hot`。更新沿用原有图鉴设置。单鸟版无法直接走这条热更新路径。没有兼容的切换接口时保留现有版本，不要全量重载或覆盖游戏目录。

## 源码目录

| 目录 | 内容 |
| --- | --- |
| `src/scripts/` | 听声辨鸟、图鉴、栖点和羽色的游戏脚本 |
| `src/runtime/`、`src/common/` | 鸟类行为、原生菜单和共用的加载器接口 |
| `src/phone/`、`src/progress/` | 手机和进度图鉴的原生组件 |
| `assets/audio/`、`assets/fonts/` | 按鸟种整理的实录、补充字形和授权说明 |
| `tools/`、`installer/`、`tests/` | 资源生成与构建工具、安装器和回归测试 |

`kingfisher` 是「翠鸟」的英文。这个模组最初只做普通翠鸟。捕鱼等专属行为放在 `src/runtime/kingfisher/`。为了让加载器继续识别已有安装和存档，打包时仍沿用 `Kingfisher.asi` 等[安装文件名](docs/Development.md#components)。

## 资料与授权

[听声辨鸟详解](docs/BirdID.zh-CN.md) · [野外验收路线](docs/FieldTest.zh-CN.md) · [实拍参考](docs/MotionReferences.zh-CN.md) · [新增鸟种指南](docs/Adding-a-bird.zh-CN.md)

非官方模组。项目代码采用 [GPL-3.0-only](LICENSE)。翠鸟录音采用 CC BY-SA 4.0，乌鸫和夜鹰录音采用 CC BY-NC-SA 4.0，限非商业使用。补充字形采用 SIL OFL 1.1。完整来源见[录音、字体及代码署名](THIRD_PARTY.md)。请将含游戏衍生资源的构建包留在本机。
