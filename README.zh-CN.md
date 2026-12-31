<p align="center"><a href="README.md">English</a>　/　<b>简体中文</b></p>

![Grand Bird Watch · 翠鸟叼鱼出水，两只乌鸫在岸边争抢一条蚯蚓](docs/art/grand-bird-watch-poster-v3.jpg)

<p align="center">
  <a href="#install"><img src="docs/brand/install-zh.svg" width="29%" alt="下载与安装"></a>
  &nbsp;
  <a href="#controls"><img src="docs/brand/controls-zh.svg" width="29%" alt="功能介绍"></a>
  &nbsp;
  <a href="#uninstall"><img src="docs/brand/uninstall-zh.svg" width="29%" alt="卸载"></a>
</p>

<a name="controls"></a>

## 功能

### 1. 新增四种鸟类

这四种鸟会出现在 GTA VI 故事模式中。启用图鉴后，可在 **进度 → 动物 → 鸟类** 查看第 **61–64** 项。

|  | [![岩石间的夜鹭](docs/screenshots/night-heron.jpg)](docs/screenshots/night-heron.jpg) |
| :---: | :---: |
| **普通翠鸟** | **夜鹭** |
| [![草丛里的乌鸫](docs/screenshots/blackbird.jpg)](docs/screenshots/blackbird.jpg) | [![伏在碎石地上的普通夜鹰](docs/screenshots/nightjar.jpg)](docs/screenshots/nightjar.jpg) |
| **乌鸫** | **普通夜鹰** |

### 2. 鸟声雷达

在游戏手机上点开乌鸫图标，进入**听声辨鸟**。应用可识别原版图鉴的 60 种鸟和新增的四种鸟，也会列出打开前 **10 秒**内捕捉到的鸣声。

| [![听声辨鸟的键盘操作提示](docs/screenshots/bird-id-keyboard.jpg)](docs/screenshots/bird-id-keyboard.jpg) | [![听声辨鸟的手柄操作提示](docs/screenshots/bird-id-gamepad.jpg)](docs/screenshots/bird-id-gamepad.jpg) |
| :---: | :---: |
| **键盘 · F 键追踪** | **PlayStation 手柄 · △ 键追踪** |

- **定位**　将光标移到某只鸟上，雷达会标出它最后一次鸣叫的位置。
- **追踪**　按 <kbd>△</kbd>（Xbox <kbd>Y</kbd>，键盘看右下角提示）。一声可标记鸣叫点，同一只鸟叫过两声且仍可定位时可开启动态追踪。再按一次停止追踪并移除地图标记。
- **清空**　列表最多保留 **30 条**记录。按 <kbd>□</kbd>（Xbox <kbd>X</kbd>，键盘 <kbd>空格</kbd>），松开后确认清空。

<a name="install"></a>

## 下载与安装

需要 64 位 Windows、GTA VI 1.0.2.1 和装有 [VISE](https://github.com/letilav0/VISE/releases) 的受支持启动器。

1. **[打开 Grand Bird Watch 发布页](https://github.com/GrandBirdWatch/grand-bird-watch/releases)**，在 **Assets** 下找 `Grand-Bird-Watch-0.8.0-alpha.13-Windows-x64.zip`。如果只有 **Source code**，该版本还没有玩家包。
2. 右键选择「全部解压」，放在游戏和启动器目录之外。安装完成后可以删除解压文件夹，其中的安装记录和升级备份也会一起删除。以后[卸载](#uninstall)时可重新解压。
3. 双击 **Install.bat**。从列表中选择启动器，即使只找到一个也要选。核对目录后输入 **Y** 确认。如果提示选择游戏目录，选 GTA VI 所在文件夹。看到 **DONE** 就装好了。

**升级**　解压新包，双击里面的 **Install.bat**。如果安装程序提示有游戏资源暂时无法切换，原来的版本会保留。

<details>
<summary>支持的启动器和 VISE 版本</summary>

- VODKA、VODKA Continued 需要 VISE 0.9.5 或更高版本。
- 原生 LMB 需要 VISE 1.1.0 或更高版本。
- Tequila 原生 PC 版使用启动器自带的 VISE 1.2.2 适配版。

四种启动器共用一份玩家包，内含 Python 和安装工具。备好玩家包和 VISE 后，首次安装也无需联网。遇到不兼容的整合版，安装程序会保留原状。

</details>

<a name="uninstall"></a>

## 卸载

双击解压文件夹里的 **Uninstall.bat**，选择安装过本模组的启动器，核对目录后输入 **Y**。等到出现 **DONE** 即可。

[许可证](LICENSE) · [鸟鸣录音、字体及署名](THIRD_PARTY.md)
