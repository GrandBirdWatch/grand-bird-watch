# Grand Bird Watch · 0.7.0-beta.2

[简体中文](README.zh-CN.md) · [Download](https://github.com/GrandBirdWatch/grand-bird-watch/releases/latest) · [Install](#install)

![Grand Bird Watch poster featuring a fishing kingfisher and two blackbirds tugging on a worm](docs/art/grand-bird-watch-poster-v3.png)

**Grand Bird Watch** adds wild birds to GTA VI story mode. The **Common Kingfisher** is the first species in the mod. The other birds in the poster are part of the project artwork.

## Install

**Requirements** · GTA VI **1.0.2.1** in story mode on Windows x64, VODKA installed outside the game folder, and **VISE 0.9.5 or later**. [VODKA](https://github.com/skuza-oss/vodka) · [VISE Windows Runner Bundle](https://github.com/letilav0/VISE/releases/latest)

### Recommended · Offline installer

1. Download or build the complete **Offline-Setup.zip** and extract it outside the game folder.
2. Close GTA VI and VODKA, then double-click **Install Grand Bird Watch.cmd**. Select the folder containing `vodka.exe` if prompted.

The complete ZIP includes everything the installer needs. The current public release offers the source ZIP and a separate installer launcher. [GitHub Releases](https://github.com/GrandBirdWatch/grand-bird-watch/releases/latest) · [Build the offline installer](docs/Development.md#offline-windows-installer)

Setup checks VISE and writes to the external runner. Your original game files stay untouched.

## In game

Walk along a river bend, lake or wetland. Listen for a short, sharp call and watch just above the water. Kingfishers often turn up along the same shores as great egrets and glossy ibises.

Watch one hover, dive and return to a branch with its catch. It stuns the fish against the branch before swallowing it headfirst. Males have an all-dark bill and females have an orange lower bill. The flight call and perched song come from field recordings.

With the optional field guide card installed, discovering either bird unlocks the Common Kingfisher in **Progress → Animals → Birds**. [Gameplay guide](docs/Gameplay.md)

## Debug menu

Open **F4 → Extensions & Custom Menus → Grand Bird Watch**.

| Action | What it does |
| --- | --- |
| **Find Kingfisher** | Marks a nearby bird. **Wild KF (120 m)** shows the nearby wild count. |
| **Spawn Kingfisher** | Spawns a bird facing you at an available perch in the camera view. |
| **Test Fishing** | Starts a hunt from a shoreline perch. The bird returns to the same perch with its catch. |
| **Animation Preview** | Pick an animation and numbered variant, then select **Play Once**. |
| **Refresh Nearby Birds** | Refreshes ambient birds within 120 m. **Bird Refill** shows how many kingfishers appeared in that round. **Spawn Rate** starts at **3x** for the mod’s perch spawns. |
| **Perch Map** | Shows nearby native perches on the pause map. Defaults to off. |

The current source also includes **More Tools → Auto Perch Scan**, off by default. Native spawns and manual refresh still work when it is off.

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

Unofficial mod. The project code uses GPL-3.0-only and the field recordings use CC BY-SA 4.0. [License](LICENSE) · [Credits](THIRD_PARTY.md)

[Release notes](docs/releases/v0.7.0-beta.2.md) · [Developer guide](docs/Development.md) · [Adding a bird (中文)](docs/Adding-a-bird.zh-CN.md)
