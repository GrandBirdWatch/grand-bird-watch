# Grand Bird Watch · 0.7.0-beta.1

[简体中文](README.zh-CN.md)

**Grand Bird Watch** adds birds to GTA VI story mode for players to find, observe and discover in the field guide. More species are planned.

## Available now · Common Kingfisher

The first species is the **Common Kingfisher (*Alcedo atthis*)**. Watch it skim the water, hover before a dive and carry its catch back to a branch.

- **Wild kingfishers.** Look for them along rivers, lakes and wetlands, especially where great egrets and glossy ibises feed. Listen for the short flight calls or the song from a perch. Both come from field recordings.
- **Fishing.** The bird dives, brings a struggling fish back to its perch, stuns it against the branch and swallows it headfirst.
- **Two appearances and one field guide entry.** The male has a dark bill. The female has an orange lower bill. Discover either to unlock the shared photo and description in **Progress → Animals → Birds** when the optional card is installed.

**Works with** GTA VI **1.0.2.1** in story mode on Windows x64, using an external **VODKA** runner with **VISE 0.9.5 / 0.9.7**. Setup builds the assets locally from your copy of the game. [VODKA](https://github.com/skuza-oss/vodka) · [VISE 0.9.5](https://github.com/letilav0/VISE/releases/tag/v0.9.5) · [VISE 0.9.7](https://github.com/letilav0/VISE/releases/tag/v0.9.7)

## Install

If you already have a prepared local installer ZIP, extract it outside the game, close VODKA and run **Install Grand Bird Watch.cmd**. The steps below build a package from source. [Offline Windows installer](docs/Development.md#offline-windows-installer)

1. Install the **VISE 0.9.5 / 0.9.7 Windows Runner Bundle** in VODKA. Enable Menu, VFS, Luau, the standard script libraries and `vise-textures.asi`. Disable `texswap.asi` to avoid a texture conflict.
2. Get **PowerShell 7**, **Python 3.11 or 3.12 x64**, and **vicerpf 0.7.0** with its matching `names.txt`. [PowerShell](https://github.com/PowerShell/PowerShell/releases) · [Python](https://www.python.org/downloads/) · [vicerpf](https://github.com/0x000NULL/vicerpf/releases/tag/v0.7.0)
3. Close the game and VODKA. Download or clone this repository outside the game folder. Open PowerShell 7 in the folder containing `Setup.ps1`, then set the runner path and check the installation.

```powershell
$runner = 'D:\VODKA'
python -B .\kingfisher\manage.py check-deps --runner $runner
```

The check lists missing or disabled VISE components and texture conflicts. Point it to the folder containing `vodka.exe`. You can also run it on an existing installation.

4. Set the game and tool paths below, then run Setup. It repeats the runner checks before downloading dependencies or building files.

```powershell
.\Setup.ps1 -Game 'D:\Games\GTA VI' -Runner $runner -Vicerpf 'D:\Tools\vicerpf.exe' -Names 'D:\Tools\names.txt' -Grid
```

**`-Grid`** adds the Progress card. The first build downloads its dependencies and may need several GB of temporary space. Setup writes to the project and the external runner. Treat the runner’s `data/ttdb` as read-only because it may link to the original game textures.

## How to see it in game

1. Load your story save and visit a river bend, a lakeshore or a wetland. Listen for sharp whistles and look just above the water for blue plumage.
2. Follow the bird to a low branch and give it room. From the side you can see the bill colour and watch it look down for fish.
3. Discover the bird through normal play. With the card installed, **Progress → Animals → Birds** shows it as entry **61**.

## The F4 debug menu

Open **F4 → Extensions & Custom Menus → Grand Bird Watch**.

| To do this | Use |
| --- | --- |
| Find a nearby bird | Check **Wild KF (120 m)**. Select **Find Kingfisher** to mark a bird. |
| Find a perch | **Perch Map** starts **Off**. Choose **Elevated** or **All**, then open the pause map to see the pins. |
| Spawn a bird | Frame a free perch within 120 m and select **Spawn Kingfisher**. To spawn in front of the camera, choose **More Tools → Spawn in View**. **Toggle 10x Size** affects the next spawn. |
| Watch a hunt on demand | Frame a shoreline perch and select **Test Fishing**. The bird returns to its starting perch. Select it again to repeat the hunt or use **Stop Test** to finish. |
| Play one clip | Open **Animation Preview**, choose **Animation** and a numbered **Variant**, then select **Play Once**. The preview bird stays 2 m above ground with AI off and holds the final pose. Use **Remove Preview** when finished. |
| Test wild spawns | Change **Spawn Rate** from its **3x** default. **Refresh Nearby Birds** repopulates ambient birds within 120 m, including other species. |

## First beta

- **Wild encounters** include natural shoreline spawns at the default 3x rate. Debug map pins start off.
- **Animation Preview** has 84 clips you can play individually.
- **Flight and perching** use sparrow animations for takeoff, acceleration, wingbeats, gliding, landing and perched idle. The mod also uses a stock dying animation when the engine allows it.

[Beta release notes](docs/releases/v0.7.0-beta.1.md)

## Update or remove

- **Update an installed copy.** Build to a fresh output folder. For compatible plugin or script changes, run `python dist/next/manage.py update --runner $runner` if you built into `dist/next`, then choose **Reload Eligible Plugins** in VISE for ASI changes. Changes to models, texture additions or shared game tables require reinstalling with the game and runner closed. [Update guide](docs/Development.md#integrating-with-a-runner)
- **Remove.** Close the game and runner, then run `python dist/Kingfisher/manage.py remove --runner $runner` from the source folder. Keep `Kingfisher-local.json` in the runner so the uninstaller can identify the installed files.

## Reporting a problem

When reporting a problem, include the game and mod versions, the location or menu action, and the relevant Kingfisher and VISE lines from the runner’s `vise.log`. [Gameplay notes](docs/Gameplay.md)

## Source, licence and credits

This is an unofficial mod. The original code is GPL-3.0-only. Provide corresponding source when distributing covered binaries. The two field recordings are CC BY-SA 4.0. [Licence](LICENSE) · [Recording and dependency credits](THIRD_PARTY.md)

[Developer guide](docs/Development.md) · [Adding a bird (中文)](docs/Adding-a-bird.zh-CN.md)
