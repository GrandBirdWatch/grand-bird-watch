# Grand Bird Watch · 0.8.0-alpha.13

[简体中文](README.zh-CN.md) · [What's new](docs/releases/v0.8.0-alpha.13.md) · [Releases](https://github.com/GrandBirdWatch/grand-bird-watch/releases) · [Install and update](#install-and-update)

**Grand Bird Watch** adds four wild birds and a birding app to GTA VI story mode. Hear a sharp whistle over the river? Open **Bird ID** on the in-game phone, mark the call and look for a flash of blue just above the water.

![A kingfisher rises from the water with a fish while two blackbirds tug at a worm](docs/art/grand-bird-watch-poster-v3.png)

## Where to look

Start at a river bend in daylight, then revisit the same stretch of water after dark. Watch the low branches by day and the shallows and woodland edges at night.

| Species | When and where | What to watch for |
| --- | --- | --- |
| **Common Kingfisher** | 06:00–18:00 on low branches along rivers and lakes | A streak of blue skims the surface. After a dive, the bird returns to a branch, strikes the fish against it and swallows it headfirst. |
| **Black-crowned Night Heron** | High above wetlands by day, in the shallows after dark | A long wait with its neck tucked in, then a sudden strike. |
| **Chinese Blackbird** | Dry ground from 08:00 to 16:00, singing perches around dawn and dusk | Several quick steps, a sudden stop to look up, sometimes a tug at an earthworm. |
| **Grey Nightjar** | Woodland edges and clearings from dusk to dawn | Short flights and glides back to a perch. The white throat patch pulses with each note. |

With the optional guide enabled, look under **Progress → Animals → Birds** for entries 61–64 in the order above. Your call history and discovery progress are separate.

## Bird ID on your phone

Open the **blackbird icon** on the in-game phone. Bird ID looks back **10 seconds** for calls you just heard. Each individual has one row, sorted by its last call. The list keeps **30 records**. When it fills up, a new bird replaces the oldest untracked entry. Quiet birds stay on the list when you put the phone away.

Scroll up or down to preview a bird's last call on the radar. Confirm switches between the list and details. Back returns to the list, then to the phone's home screen. Leaving the app clears the preview. To keep a marker, press **Triangle** (Xbox **Y**) in either view. The lower-right prompt follows your current device and control bindings.

| Native prompt | When it appears | What the bird icon does |
| --- | --- | --- |
| **Track last call (fixed)** | One call, or a saved location | Stays at the last call site. It moves only when the same bird calls again. |
| **Track bird (live)** | Two calls from the same bird while the game can still locate it | Follows the bird on the map and minimap. |

- **Switch or stop.** Press Triangle on another row to switch targets or on the current target to stop. If you marked the first call, the second updates the point. Press Triangle to stop fixed tracking, then again to start live tracking.
- **Look closer.** Use Focus within 30 metres of the bird to see a cyan highlight. Both modes end after three minutes or beyond 300 metres. A fixed marker clears after three seconds within eight metres of it. Live tracking also ends if the bird dies or disappears for five seconds.
- **Manage the list.** Stopping removes the marker and keeps the record. To clear all records, press **X / Space** in the list, release it, then confirm. Guide progress stays intact.

### Why did I hear a bird that never appeared in the list?

Bird ID estimates which bird called from in-game playback events and bird movements. It never uses your microphone. It covers all 60 original guide entries, the four additions above and several birds outside the guide. Ambient sounds can lack an individual source, and movements can produce false positives. Some distant calls have only a location and support fixed tracking only.

The default listening radius is **250 metres**. Change it under **F4 → Extensions & Custom Menus → Grand Bird Watch → Phone app**. The range is 25–500 metres. The tracking limit stays at 300 metres.

The phone, map labels, guide text and menus follow the game's 13 text languages. The other menu sections are **Bird debugging**, **Habitat map** and **Mod maintenance**. If the VISE menu font lacks a character, some menu labels use alternate wording or a supported language. Species names on the phone and in the guide stay intact.

## Install and update

This source prerelease targets **GTA VI 1.0.2.1 story mode on Windows x64**. The standard build supports an external [VODKA](https://github.com/skuza-oss/vodka) runner with VISE 0.9.5 or later. Native LMB 0.9.1 targets [VISE 1.1.0](https://github.com/letilav0/VISE/releases/tag/v1.1.0) and has been tested in a simulated host. Tequila Native uses a separate port. Keep the standard updater out of that folder.

| Goal | File to use |
| --- | --- |
| Build the four-bird version | Check the version on the [Releases page](https://github.com/GrandBirdWatch/grand-bird-watch/releases) and choose `Grand-Bird-Watch-0.8.0-alpha.13-source.zip`. The older 0.7 release includes only the kingfisher. |
| Use an existing local build | `Grand-Bird-Watch-0.8.0-alpha.13-Windows-Launcher.zip` provides the installer and Python runtime. Supply your locally built package separately. |
| Verify downloads | Compare both ZIPs against `SHA256SUMS.txt` from the same release. |

### Build from source

Extract the source outside the game directory. Install [PowerShell 7.2+](https://github.com/PowerShell/PowerShell/releases), [Python 3.11 or 3.12 x64](https://www.python.org/downloads/windows/) and [vicerpf 0.7.0](https://github.com/0x000NULL/vicerpf/releases/tag/v0.7.0). Open PowerShell in the source folder containing `Setup.ps1` and replace the example paths. Skip the first command if you already have a [name list built by vicerpf](docs/Development.md#model-names).

```powershell
& 'D:\Tools\vicerpf.exe' names build 'D:\Games\GTA VI' --names 'D:\Tools\names.txt'
.\Setup.ps1 -BuildOnly -Game 'D:\Games\GTA VI' -Vicerpf 'D:\Tools\vicerpf.exe' -Names 'D:\Tools\names.txt'
```

This reads the game files and creates a local package in `dist/Grand-Bird-Watch`. Choose a fresh folder with `-Output` if that path exists. For a new runner, start with the [dependency and conflict checks](docs/Development.md#integrating-with-a-runner).

**Already running the four-bird build?** Keep the receipt in the external runner. Follow the [hot update guide](docs/Development.md#integrating-with-a-runner) to use `hot` and `check-hot` from the new package. Updates preserve your guide setting. The single-species 0.7 build cannot use this migration path. If the runner cannot switch a component live, keep the existing version. Avoid global reloads and leave the game directory untouched.

## Source layout

| Directory | Contents |
| --- | --- |
| `src/scripts/` | In-game scripts for Bird ID, the guide, perches and plumage |
| `src/runtime/`, `src/common/` | Bird behavior, native menus and shared host interfaces |
| `src/phone/`, `src/progress/` | Native phone and Progress components |
| `assets/audio/`, `assets/fonts/` | Field recordings by species, supplemental glyphs and credits |
| `tools/`, `installer/`, `tests/` | Asset generators and build tools, installer and regression tests |

The project started with the Common Kingfisher. Its fishing behavior lives in `src/runtime/kingfisher/`. The build keeps [installed filenames](docs/Development.md#components) such as `Kingfisher.asi` so the runner can recognize existing installations and saved data.

## Further reading and credits

[Kingfisher behavior](docs/Gameplay.md) · [Development](docs/Development.md) · [Bird ID details (中文)](docs/BirdID.zh-CN.md) · [Field references (中文)](docs/MotionReferences.zh-CN.md)

Unofficial mod. Project code is licensed under [GPL-3.0-only](LICENSE). Kingfisher recordings use CC BY-SA 4.0. Blackbird and nightjar recordings use CC BY-NC-SA 4.0 for noncommercial use only. Supplemental glyphs use SIL OFL 1.1. See [recordings, fonts and code credits](THIRD_PARTY.md). Keep builds containing game-derived assets private.
