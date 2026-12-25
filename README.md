# Grand Bird Watch · 0.8.0-alpha.9

[简体中文](README.zh-CN.md) · [Download](https://github.com/GrandBirdWatch/grand-bird-watch/releases/latest) · [Install](#install)

![Grand Bird Watch poster featuring a fishing kingfisher and two blackbirds tugging on a worm](docs/art/grand-bird-watch-poster-v3.png)

**Grand Bird Watch** adds wild birds to GTA VI story mode. The local alpha includes **Common Kingfisher, Black-crowned Night Heron, Chinese Blackbird and Grey Nightjar**. Motion updates use new streaming names alongside the existing generation. The original game folder stays read-only.

## Install

**Requirements** · GTA VI **1.0.2.1** in story mode on Windows x64, VODKA installed outside the game folder, and **VISE 0.9.5 or later**. [VODKA](https://github.com/skuza-oss/vodka) · [VISE Windows Runner Bundle](https://github.com/letilav0/VISE/releases/latest)

### Hot update for the four-bird build

From alpha.8 to alpha.9, only the plugin and a separate Luau script change. Use `manage.py hot` with your runner and game paths, then **Grand Bird Watch → 只重载观鸟模组**. The script watcher picks up the new file. This update needs no VFS scan. **羽色贴图** shows the selected bird's three texture sets. A cached count means that current delivery is unconfirmed. Keep the original provider running, since a disconnected provider cannot deliver missing pages.

1. For models alone, use `python -B manage.py hot-models --runner D:\VODKA --game "D:\Games\GTA VI"` in the new package. This preserves the loaded plugin and all original files. Use `hot` for a full update only when a targeted plugin reload is available.
2. Remove the preview and end tests. Select **F4 → Extensions & Custom Menus → VISE VFS (mods/ & stream/) → Rescan mods/ & mods/stream/**. A resident model can stay on the previous generation until the bird leaves streaming range and VFS rescans.
3. Run `python -B manage.py check-models --runner D:\VODKA --game "D:\Games\GTA VI"`. It verifies the 24 medium and low detail model bindings and the current texture provider. For a plugin update, use **Grand Bird Watch → Reload GBW Only (alpha.6) / 只重载观鸟模组 (alpha.7)** when available and verify with `check-hot`, which also checks the process, version and 11 animation dictionaries.
4. Avoid the global reload button. It can disconnect the texture provider. If the current GBW has no targeted reload and plugin watching is disabled, retain its plugin. Model updates alone do not change debug or animation code.

## In game

Walk along a river bend, lake or wetland. Listen for a short, sharp call and watch just above the water. Kingfishers often turn up along the same shores as great egrets and glossy ibises.

Kingfishers watch the water by day and usually plunge directly from a low perch when the route is clear. They also hover before diving. They sometimes move along the bank after feeding. New hunts stop at 18:00, and a bird that already holds a fish finishes its meal. A kingfisher stuns the fish against the branch before swallowing it headfirst. Males have an all-dark bill and females have an orange lower bill. The flight call and perched song come from field recordings.

Look for blackbirds on dry ground from 06:00 to 18:00. They hurry forward with their heads down and tails high, stop to look up, and occasionally pull earthworms from the soil. They sing from perches most often in the morning and late afternoon and roost at night. The [song](https://xeno-canto.org/1180530) and [alarm](https://xeno-canto.org/1136970) use Bo Shunqi’s recordings of Chinese Blackbirds in Shanghai. Night herons roost above wetlands by day. After dark, they spend long periods watching the shallows and occasionally strike. The strike has no prey prop.

Grey Nightjars sleep on a sheltered branch or dry ground by day. They make short hunting flights over clearings after dusk, banking and gliding before returning to a perch. They call in bouts around dusk and dawn, with longer pauses later at night. The white throat pulses with each note while the head stays still. At night, their intermittent directional call fades to silence at 250 m. If no local nightjar is present, a call can come from a habitat point 95–230 m away. The sound comes from [Tiantian Zhao’s Grey Nightjar field recording in Nanjing](https://xeno-canto.org/815589). Select **夜鹰闭眼睡觉** or **夜鹰张嘴鸣叫** in the nightjar menu to preview either behavior.

The optional guide adds entries 61–64 under **Progress → Animals → Birds**. [Gameplay guide](docs/Gameplay.md)

## Debug menu

Open **F4 → Extensions & Custom Menus → Grand Bird Watch**.

Select a species and press its action. Playback, repeat, audio previews and fixed spawns first remove manual test birds across all four species, cancel outstanding test spawns and clean up test props. Wild birds remain. Only the latest action plays. If cleanup times out, playback is cancelled.

| Menu label | Action |
| --- | --- |
| 选择鸟种 | Choose a bird. The species-specific actions appear directly below. |
| 夜鹰闭眼睡觉 / 夜鹰张嘴鸣叫 / 夜鹰展翅 | Sleep, call with a field recording, or raise the wings. |
| 乌鸫快走急停 / 乌鸫拔出并吞下蚯蚓 | Run and pause, then pull and swallow a worm at the previous endpoint. |
| 乌鸫抬头鸣唱 / 试听乌鸫警戒声 | Sing with the recording or listen to four alarm notes without spawning a bird. |
| 夜鹭静立观望 / 夜鹭伸颈捕鱼 | Watch the water for ten seconds or strike. |
| 翠鸟俯冲捕鱼并返回 / 翠鸟飞上附近树枝 | Fish from an available perch or land on a nearby branch. |
| 清除所有测试鸟 | Clear all manual birds and pending tests from any species page. |
| 观察角度 / 更多通用动作 | Rotate the preview or select a clip and variant. The three kingfisher fishing stages have separate buttons. |
| 生成方式 | Natural follows the daily routine. Fixed keeps the position and uses a fresh bird for each action. |
| 在眼前生成 / 在附近栖息地生成 | Spawn in view or at a suitable site. Natural spawns can coexist. |
| 查找一次（120 米） | Search once per click and mark one result for up to 60 seconds. No automatic refresh. |
| 地图显示全部生成点 | Off by default. View the atlas and cycle through 24 pins per page, ordered by distance to the waypoint or player. |
| 野外自然生成 | Toggle future encounters for the three additions. Enabled by default. |
| 刷新附近野生鸟 / 野生翠鸟出现频率 | Refresh nearby wild birds or adjust the kingfisher spawn rate. The default rate is 3x. |

[Field test route (中文)](docs/FieldTest.zh-CN.md) · [Photo and motion references (中文)](docs/MotionReferences.zh-CN.md)

The kingfisher menu also includes **更多翠鸟工具 → 自动搜索栖枝**, off by default. Native spawns and manual refresh still work when it is off.

## Build from source

<details>
<summary>Show tools and the setup command</summary>

Download the **source ZIP** and extract it outside the game folder. [GitHub Releases](https://github.com/GrandBirdWatch/grand-bird-watch/releases/latest)

Install PowerShell **7.2+**, Python **3.11 or 3.12 x64**, and **vicerpf 0.7.0** with its matching `names.txt`. [PowerShell](https://github.com/PowerShell/PowerShell/releases) · [Python](https://www.python.org/downloads/windows/) · [vicerpf](https://github.com/0x000NULL/vicerpf/releases/tag/v0.7.0)

In VISE, enable Menu, VFS, Luau, the bundled script libraries and `vise-textures.asi`. Disable `texswap.asi`. The setup script checks these before building.

In PowerShell, open the extracted source folder. Replace the example paths with yours and run the command.

```powershell
.\Setup.ps1 -Game 'D:\Games\GTA VI' -Runner 'D:\VODKA' -Vicerpf 'D:\Tools\vicerpf.exe' -Names 'D:\Tools\names.txt' -Grid
```

Use `-Grid` to install the field guide card. Use `-BuildOnly` to prepare a local package without installing it. [Build, update and uninstall guide](docs/Development.md)

</details>

## Project

Unofficial mod. The project code uses GPL-3.0-only and the kingfisher recordings use CC BY-SA 4.0. The blackbird and nightjar recordings use CC BY-NC-SA 4.0, for noncommercial use only. [License](LICENSE) · [Credits](THIRD_PARTY.md)

[Release notes](docs/releases/v0.7.0-beta.2.md) · [Developer guide](docs/Development.md) · [Adding a bird (中文)](docs/Adding-a-bird.zh-CN.md)
