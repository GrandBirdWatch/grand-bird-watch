# Developing Grand Bird Watch

[Adding a bird (中文)](Adding-a-bird.zh-CN.md) covers species IDs, shared tables, animation, habitat, discovery and coexistence tests.

Start with [Setup.ps1](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/Setup.ps1) in PowerShell 7 on Windows x64.
Use the [player guide](../README.md) for supported versions and local inputs.
Follow the [current regression procedure](Adding-a-bird.zh-CN.md#current) for new birds and fixes.
Use the [rigging and animation procedure](Adding-a-bird.zh-CN.md#rigging) for bind transforms, per-LOD joint palettes, clip encoding and frame-by-frame checks.
Keep source, dependencies, build trees, backups and the external VISE runner
outside the game directory. All game inputs are read-only. The project uses
an external VFS overlay and VISE hot reload for compatible runtime updates.

The `VERSION` file supplies the ASI metadata and the packaged version. Keep the
two player guides and the prerelease tag in sync with it.

## Build and test

```powershell
$game = 'D:\Games\GTA VI'
$tool = 'D:\Tools\vicerpf.exe'
$names = 'D:\Tools\names.txt'
.\Setup.ps1 -Game $game -Vicerpf $tool -Names $names -BuildOnly
```

Run these commands from the source root. By default, Setup writes the package
to `dist/Grand-Bird-Watch`. If that directory exists, use a fresh path such as
`-Output dist/next` and use the same path in the checks below.

The build and Windows CI both run `python -B tests/regression.py`. To run the
same tests without game files, install the pinned packages in `requirements.txt`
and run `./tools/Prepare-ViseSource.ps1` first. Missing dependencies for
skinning, LOD or motion packing fail the run. An unpacked source ZIP can only
skip the Git index check. The local build also verifies geometry, textures,
discovery order, VFS streams, the ASI entry point, menu registration and bird
behavior in a simulated host. These checks do not establish in-game appearance.

For an offline build, first install the dependencies in `requirements.txt`,
supply Zig 0.14.1 and unpack [VISE v0.9.5](https://github.com/letilav0/VISE/tree/v0.9.5)
under `build/deps/VISE-0.9.5`. Save the [VISE 1.1.0 Luau validator](https://raw.githubusercontent.com/letilav0/VISE/e447e6cd609ea392f3ad6ba88ffd07c0f780cb84/scripts/validate-luau-scripts.py)
as `build/deps/VISE-0.9.5/scripts/validate-luau-scripts-1.1.0.py`. Keep the SDK's
original validator alongside it. This location lets the newer validator read
the 0.9.5 Luau declarations. The build checks its digest and uses the
1.0.2.1 profiles from the pinned SDK. This validates both the
legacy nearby-ped path and the optional pool snapshot calls in Bird ID.
Pass `-UseSystemPython -Zig D:\Tools\zig.exe`
to Setup.
The build uses the VISE source tree for SDK headers, stream tools and the
task helper. It only patches a generated task helper in `build/kf-runtime`.

### Model names

Use a local name list built by vicerpf for your game version. If a build reports
`--join: no model` for the falcon, check the input file. A list containing only
`crb_falcon_peregrineamerican_m_00_body_00+hi.#dd` can miss the model.
The working list includes the bare stem `crb_falcon_peregrineamerican_m_00_body_00+hi`.
Use `names build` with a fresh output path outside the game. This keeps
your existing list intact. vicerpf normally includes a public name list
in the search. Its `--offline` option limits the search to local inputs.

## Components

| Location | Responsibility |
| --- | --- |
| `src/common/` | Minimal VISE host, typed native calls and runtime TLS mapping |
| `src/runtime/` | ASI, debug menu, behavior, audio playback and C++ tests |
| `src/runtime/kingfisher/` | Kingfisher-specific behavior, preview scale and plumage effects |
| `src/phone/` | Native phone and menu components, language support and tests |
| `src/progress/` | Tequila Native Progress grid component, build and checks |
| `src/scripts/` | Bird ID, perch map, optional bird guide and feather texture references |
| `assets/audio/`, `assets/fonts/` | Licensed field recordings by species, glyph atlas and attribution |
| `tools/build.ps1`, `src/runtime/build.ps1` | Assemble the package and build its runtime components |
| `tools/model/`, `tools/species/` | Bird proportions, plumage, bill variants, mesh and rig validation |
| `tools/motion/`, `tools/runtime/` | Flight sampling, previews, motion packing and audio preparation |
| `tools/registration.py`, `tools/population/`, `tools/textures.py` | Species registration, overlays and VISE texture additions |
| `tools/guide.py`, `tools/progress_card.py` | Bird collection, story stats and optional loose Progress tile |
| `tools/perch_sites.py` | Build the shoreline index from local terrain, water and scenario data |
| `tools/manage.py` | Installation, integrity check, compatible updates and removal |

The standard package keeps the names VISE uses for script ownership and saved
data. Use the source names when editing and the installed names when checking
the external runner.

| Source | Installed file |
| --- | --- |
| `src/runtime/GrandBirdWatch.cpp` | `plugins/Kingfisher.asi` |
| `src/scripts/BirdID.luau` | `scripts/KingfisherBirdID.luau` |
| `src/scripts/BirdGuide.luau` | `scripts/KingfisherGrid.luau` (optional) |
| `src/scripts/Perches.luau` | `scripts/KingfisherPerches.luau` |
| `src/scripts/Plumage.luau` | `scripts/KingfisherPlumage.luau` |

## Texture verification

Follow the [GBW texture authoring procedure](Adding-a-bird.zh-CN.md#plumage)
for UV layout, masks, final keys, outfit routing, mip encoding and live checks.
Record [photographic and video references](MotionReferences.zh-CN.md#coverage)
for each model and action before production.

The source PNG names stay stable. See `tools/textures.py` for the final
suffixed names and shard 2 keys. The model, kit and metadata use these same
IDs. The builder reads only the stock directory to choose the BC7 sRGB template
and its four mip chunks. The VISE 0.9.5 parser and planner run in check_vfs.exe
against the real pool. They must preserve every old descriptor and append twelve
textures with zero replacements. Keep the game folder as the second argument
when running that executable manually. The VISE plugin scans .dgtex at startup.
After visible spawns, check-log requires the table swap, index, all twelve
registrations, feathers and at least one body read per species. VISE limits per-key logging
to its first 64 requests. Check both body variants at near and far distances.
The nightjar uses its second body map for closed eyes.

Alpha.10 requires the 18 versioned `_m10` motion dictionaries. Keep the 11 `_m08` entries intact. Follow the stream registration steps below before the targeted plugin reload. The three Luau files are watched independently.
The ASI confirms the current pool before requesting the twelve GBW maps via
`KingfisherPlumage.luau`. The script owns the texture references across ASI
reloads. A disconnected provider cannot service new reads. `check-hot` checks
the current ASI report for all twelve keys. It also requires a wing read
and at least one body read per species from the current provider. Missing
logs mean insufficient evidence, including when VISE limits detailed reads.
Check the actual colours in game even if all twelve keys report ready.

Use `python -B tools/check_colors.py --game $game --mods $mods` to
decode the mounted maps and check the kit and drawable bindings offline.
The controller test exercises 1,024 transfers of pending work across reloads.
Compare `Kingfisher: resources` after clearing test birds at the same location
with per-process dedicated GPU memory over several cycles. A balanced mock
host only checks ownership and release calls.

During a live test the workspace command below samples WDDM process memory
every five seconds and records newly logged resource counts for that PID.
Start sampling before the first clear. Compare settled samples after each
clear. The counters cover the whole game process and all its mods.

```powershell
.\tools\Measure-BirdResources.ps1 -Runner D:\VODKA |
    Export-Csv -NoTypeInformation -NoClobber .\build\gbw-memory.csv
```

## Integrating with a runner

The package lists relative files and SHA-256 hashes in `Kingfisher-package.json`.
The installer checks for conflicts, stages files on the runner volume and
records the selected set in `Kingfisher-local.json`. It requires a filesystem
with hard links such as NTFS. Keep the receipt. A changed installed file
blocks removal and updates. Compare it to the original before restoring it.

Run `python -B tools/manage.py check-deps --runner D:\VODKA` to check the runner
before building or to diagnose an existing installation. It checks the VODKA or native LMB
executable, VISE bundle version and entry DLLs, target profile and native map,
VFS, textures, Menu, Luau and the libraries imported by the perch map. It also
checks the plugin, script and VFS directory settings, VFS switches and texture conflicts.
Use `check` for an existing installation. After visible spawns, `check-log`
matches the live runner PID to the latest GBW startup before accepting reads.

Native LMB 0.9.1 uses `larp.exe` and `larp_runtime.dll` at the runner root.
The VISE 1.1.0 texture provider checks `VISE_GAME_DIR` then `LARP_GAME_DIR`.
The offline checker also reads LMB's `larp-game-dir.txt` because the launcher's
environment may only exist in its child process. No stock-data junction is
created for LMB. Pass `--game` to detect a conflicting pool. The loader
directory, process path, log time and plugin PID must refer to one session.

Run `python dist/Grand-Bird-Watch/manage.py doctor --runner D:\VODKA --game "D:\Games\GTA VI"` to check a
fresh runner. Add `--grid` if you plan to include the Progress tile.
For a running four-bird installation use `manage.py hot` with the external runner.
A motion change needs new, disjoint dictionary names. Extend the revision list
in `tools/flock.py`, bump the motion suffix, and regenerate the three display hashes.
Keep old generations on the receipt until all their readers are gone. The
updater verifies ownership, stages new assets and publishes the ASI last.
Only new stream assets need **Rescan mods/ & mods/stream/** in VISE VFS.
Confirm their registrations before switching the plugin. The global plugin
reload can disconnect the open texture pool. Use **Grand Bird Watch → Mod maintenance → Reload Grand Bird Watch only**
for a targeted request when the running plugin supports it. The script
watcher handles Luau. When a targeted update is unavailable, preserve the
plugin. Use `hot-models` and `check-models` for a compatible model generation.
The 24 lower-detail files under `06-lod/addon` sort before the mounted
originals. Wait for natural eviction and rescan if any were busy.
`check-hot` requires the same process, the new version, 18 animation
registrations, all 24 drawable bindings and the active texture provider.
Inspect rendering and playback separately.
Cached shared tables, texture pools and model definitions need a live binding
before new content can ship. The hot updater refuses these changes and
leaves the existing installation intact.

## Incremental assets

The runner must be independent of the game folder. VISE registers the fish
as a separate drawable and map type. The ASI adds one row to each of ten
live population sets and restores its slots on unload. No ambient population
file or stock prop is mounted. Keep incompatible legacy installs unchanged
until a live migration exists.

The build saves seven validated inputs under
`%LOCALAPPDATA%/GrandBirdWatch/tables/1.0.2.1` for this user. Only
`deltas/*.json` go into the package for these tables. On a fresh install
the installer applies each delta and checks the resulting SHA-256.
A matching installed table can be reused during an update without the cache.
VISE 0.9.x still reads six merged loose files and an optional merged Progress
dataset through VFS. These paths remain exclusive.

### Checking a four-bird update

Point `$package` at the new local build. These examples use PowerShell from
the source root. Use the actual external runner and game paths on your system.

```powershell
$package = '.\dist\Grand-Bird-Watch'
$runner = 'D:\VODKA'
$game = 'D:\Games\GTA VI'
python -B "$package\manage.py" check --runner $runner --game $game
```

Proceed only if the installed files match the receipt and the runner can
switch the affected components. Keep the existing grid choice. The standard
manager does not support the separate Tequila Native package or a live
migration from a 0.7 installation.

```powershell
python -B "$package\manage.py" hot --runner $runner --game $game
```

Follow the component-specific steps above if the tool reports a pending
binding. Once the provider has picked up the update, verify the active session.

```powershell
python -B "$package\manage.py" check-hot --runner $runner --game $game
```

## Windows installer archives

This section documents archive contents for maintainers. Keep the existing
runner on the hot update path above. The archive launcher can select legacy
installation and migration modes and is unsuitable for live deployment.

Publishers can turn a prepared local build into a self-contained offline ZIP.
At packaging time, the builder verifies and applies the table deltas using
its local cache, then bundles the resulting VFS files and their checksums.
The end user needs VODKA or native LMB with VISE for the game, and can launch the installer
without a build tool, network connection, or table cache.

Download the [CPython 3.12.10 Windows embeddable package (64-bit)](https://www.python.org/downloads/release/python-31210/)
to `build/deps/python-3.12.10-embed-amd64.zip`, then run:

```powershell
$embed = 'build/deps/python-3.12.10-embed-amd64.zip'
$version = (Get-Content -LiteralPath VERSION -Raw).Trim()
python -B installer/build.py --python-embed $embed --output "dist/Grand-Bird-Watch-$version-local-setup.zip" --local-package dist/Grand-Bird-Watch
```

Keep archives outside the game directory.

Use `--launcher-only` to create a separate installer for an existing local build.
The complete offline ZIP contains game-derived files for private use.

## Publishing

For GitHub Releases, publish the source ZIP. Players build from it with
`Setup.ps1 -BuildOnly`. The local `dist/Grand-Bird-Watch` contains rebuilt data from the player's game.
Publish only the tracked source tree. Run the installer tests and review
`git ls-files` before creating a source release. Exclude generated assets,
archives, map coordinates, third-party binaries, photos, private recordings and local logs.
Keep the ten licensed WAV excerpts, their eight XC attribution notes,
the supplemental glyph atlas and its SIL OFL notice. The GPL
license applies to project code. See [notices](../THIRD_PARTY.md) for
separately licensed material.

```powershell
$version = (Get-Content -LiteralPath VERSION -Raw).Trim()
$name = "Grand-Bird-Watch-$version"
$out = "dist/releases/$version"
New-Item -ItemType Directory -Path $out -ErrorAction Stop | Out-Null
git archive --format=zip --prefix="$name/" -o "$out/$name-source.zip" HEAD
python -B installer/build.py --launcher-only --python-embed build/deps/python-3.12.10-embed-amd64.zip --output "$out/$name-Windows-Launcher.zip"
Get-FileHash -Algorithm SHA256 -LiteralPath "$out/$name-source.zip","$out/$name-Windows-Launcher.zip" |
    ForEach-Object { $_.Hash.ToLowerInvariant() + '  ' + (Split-Path $_.Path -Leaf) } |
    Set-Content -Encoding ascii -LiteralPath "$out/SHA256SUMS.txt"
```
