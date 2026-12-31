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
to `build/standard`. If that directory exists, use a fresh path such as
`-Output build/next` and use the same path in the checks below.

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

## Player package requirements

Apply these release criteria to every supported launcher and executable variant. Record any gaps separately from passing tests.

- Ship one Windows player ZIP with `Install.bat` for fresh installs and upgrades, and `Uninstall.bat` for removal. Use the shared `setup/launcher.py` from `gta6mod/installer/launcher.py`. Always list installed launchers and require an explicit choice and confirmation before opening the log or calling the installer. A `--runner` path is only a discovery hint. Resolve the game folder for the selected launcher and prompt if it is ambiguous. Keep every README focused on first-time players. Put changes in release notes and diagnostics in developer documentation.
- With the game closed, require no running process, current log or watcher. Verify ownership and back up the previous version before upgrading. With the game running, switch only this mod and confirm activation or deactivation in the same session. Preserve the working version if the switch is unavailable. Never force a restart, reload all plugins or write offline while session state is uncertain.
- Extract the final ZIP and use its actual buttons in both states. Test fresh install, repeat install, upgrade, removal, repeat removal, reinstall and rollback. Check multiple launchers, a loose game EXE in a parent Downloads folder, protected game paths and junctions, modified files, corrupt packages, session changes and timeouts. Verify backups and confirm that game files, user changes and other mods remain intact.
- Report disk checks, simulation, live registration, bindings and observed gameplay separately. Mark missing live checks as pending.

## Integrating with a runner

The standard build lists relative files and SHA-256 hashes in `Kingfisher-package.json`.
The installer checks for conflicts and stages files on the runner volume.
Standard runners use `Kingfisher-local.json`. Tequila uses `.gbw-native-081.json`
and checks the archive hash and NTFS identities. Keep the receipt. A changed installed file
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
created for LMB. Pass `--game` to detect a conflicting pool. For live checks, the loader
directory, process path, log time and plugin PID must refer to one session.

Run `python build/standard/manage.py doctor --runner D:\VODKA --game "D:\Games\GTA VI"` to check a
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
file or stock prop is mounted. The player installer migrates recognized legacy layouts offline.
A live migration still needs a verified handover.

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
$package = '.\build\standard'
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

## Windows player package

In the gta6mod workspace, maintain the launcher selection script in
`installer/launcher.py` at the workspace root. Run `python installer/sync.py`
there before packaging. A standalone checkout includes the synced module.

The package builder takes a complete standard build, the verified Tequila
Bird ID 20 component ZIP, the official [CPython 3.12.10 Windows x64 embedded ZIP](https://www.python.org/downloads/release/python-31210/)
and [vicerpf 0.7.0 for Windows x64](https://github.com/0x000NULL/vicerpf/releases/tag/v0.7.0)
with its adjacent license and notices. Keep the inputs outside the game and launcher.
`Setup.ps1 -BuildOnly` prepares the standard component under `build/standard`.
The default dependencies are `build/deps/GrandBirdWatch-Tequila.zip`,
`build/deps/python-3.12.10-embed-amd64.zip` and `build/deps/vicerpf/vicerpf.exe`.
Override them with `-Package`, `-Tequila`, `-PythonEmbed` and `-Vicerpf`, or set
`package`, `tequila`, `python_embed` and `vicerpf` in the local, ignored
`build/release-inputs.json`. Relative config paths start at the repository root.

```powershell
.\Release.ps1 -Draft
```

The working-tree draft goes to `dist/drafts/v<version>-<first 10 source SHA-256 digits>/`.
Use `.\Release.ps1` from a clean commit for `dist/releases/v<version>/`.
Both directories contain the Windows player ZIP, source ZIP, `Release-Notes.md`
and `SHA256SUMS.txt`. The packager verifies prepared component inputs and reads
both ZIPs back before promotion. Existing conflicting outputs are preserved.
It does not compile the native components, run the full gameplay checks or publish to GitHub.
Keep the four inputs with the matching build records. Set `$zip` below to the
Windows ZIP in the printed directory.

The catalogue maps one set of shared resources to two layouts. The standard
build targets VODKA, VODKA Continued and native LMB. Tequila uses its own
controller pinned by `NATIVE_VERSION` in `installer/install.py`, Bird ID 20, and matching integration
components for the supported VISE 1.2.2 bundle. Verify new integrations
separately before updating any hash pins.

Setup reads the seven stock tables from the player's original archives in a
fresh `Work-*` folder inside the extracted player package, applies the packaged deltas and verifies the resulting
bytes. No player compiler, installed Python, name list or developer cache is
needed. The package contains prebuilt plugins and bird assets.

The player installer writes `Install.log` and verified upgrade copies under
`Backups/` in the extracted package. The external runner contains a temporary
`.gbw-transaction` lock for same-volume staging and preserving NTFS file IDs.
It is removed after a successful switch or verified recovery. Preserve any
unresolved transaction and the matching extracted package for diagnostics.
Installed resources and ownership receipts survive deletion of the package.
A fresh extraction can uninstall or upgrade the mod.

### Validation

Use a new work directory for each run. The offline harness reads the specified
stock game and Tequila files as inputs only. It also needs the local standard
alpha.12 build, the Tequila v19 component ZIP and the developer's table cache
to recreate old installations. The extracted player entry points run against
isolated launcher trees with empty user profiles. No game is launched.

```powershell
python -B tests/regression.py
python -B tests/player_package.py --zip $zip --game $game --tequila $tequilaRoot --work build/qa-offline
python -B tests/player_live.py --package "build/qa-offline/player files" --work build/qa-live
```

Record the ZIP hash, variants, original and installed manifests, backups,
unexpected changes and failures. Preserve any interrupted transaction and
backup until ownership and recovery are confirmed. The live harness uses
synthetic processes and provider logs. Record actual session registration,
switches, texture reads, rendering, input and sound separately.

### Live limits

For compatible standard code changes the player installer checks the running
VISE session, active watchers, old and new module generations, script replies,
controller version and resource registrations. A timeout leaves a diagnostic
and requires rechecking live ownership even if disk rollback succeeded.

The current VISE interfaces cannot confirm a complete live handover of mounted
shared tables and the texture pool during a first installation or removal.
The Tequila v19 to v20 journal and phone tile also need a live handover.
Setup stops before changing these files in a running session. Do not force an
offline write or reload unrelated plugins. Offline upgrades preserve older
journals, existing guide choices and a verified backup.

### Distribution review

Keep private builds, generated game content, reference media, credentials and
logs out of the source repository. Review [third-party notices](../THIRD_PARTY.md)
before distributing an archive. Confirm permission for GBW to distribute the
adapted setup UI and game-derived assets. Retain the recording credits and the
font, Python and archive reader licenses. Publish a verified player ZIP with
`SHA256SUMS.txt` only after release review. Source snapshots are for developers.
