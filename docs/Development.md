# Developing Grand Bird Watch

[Adding a bird (中文)](Adding-a-bird.zh-CN.md) covers species IDs, shared tables, animation, habitat, discovery and coexistence tests.

Start with [Setup.ps1](https://github.com/GrandBirdWatch/grand-bird-watch/blob/main/Setup.ps1) in PowerShell 7 on Windows x64.
Use the [player guide](../README.md) for supported versions and local inputs.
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
python -B -m unittest discover -s tests -v
```

The Python installer tests use synthetic files and only the standard library.
They can run without the game. The local build also verifies geometry, textures,
discovery order, VFS streams, the ASI entry point, menu registration and bird
behavior in a simulated host. These checks do not establish in-game appearance.

For an offline build, first install the dependencies in `requirements.txt`,
supply Zig 0.14.1 and unpack [VISE v0.9.5](https://github.com/letilav0/VISE/tree/v0.9.5)
under `build/deps/VISE-0.9.5`. Pass `-UseSystemPython -Zig D:\Tools\zig.exe`
to Setup. Choose a fresh output directory with `-Output dist/next`.
The build uses the VISE source tree for SDK headers, stream tools and the
task helper. It only patches a generated task helper in `build/kf-runtime`.

## Components

| Location | Responsibility |
| --- | --- |
| `common/` | Minimal VISE host, typed native calls and runtime TLS mapping |
| `kingfisher/model/` | Body proportions, plumage, bill variants, mesh and rig validation |
| `kingfisher/motion/` | Flight sampling, feeding study and optional previews |
| `kingfisher/registration.py`, `population/` | Independent species registration, overlays and VISE texture additions |
| `kingfisher/guide.py`, `progress_card.py` | Bird collection, story stats and optional loose Progress tile |
| `kingfisher/perch_sites.py` | Build the shoreline index from local terrain, water and scenario data |
| `kingfisher/runtime/` | ASI, VISE debug menu, field audio, behavior and C++ tests |
| `kingfisher/Kingfisher*.luau` | Perch map and optional grid image |
| `kingfisher/manage.py` | Installation, integrity check, compatible updates and removal |

## Texture verification

The source PNG names stay stable. See kingfisher/textures.py for the final
suffixed names and shard 2 keys. The model, kit and metadata use these same
IDs. The builder reads only the stock directory to choose the BC7 sRGB template
and its four mip chunks. The VISE 0.9.5 parser and planner run in check_vfs.exe
against the real pool. They must preserve every old descriptor and append three
textures with zero replacements. Keep the game folder as the second argument
when running that executable manually. The VISE plugin scans .dgtex at startup.
After a visible spawn, check-log requires the table swap, index, all three
registrations, feathers and at least one body read. VISE limits per-key logging
to its first 64 requests. Check both sexes visually at near and far distances.

## Integrating with a runner

The package lists relative files and SHA-256 hashes in `Kingfisher-package.json`.
The installer checks for conflicts, stages files on the runner volume and
records the selected set in `Kingfisher-local.json`. It requires a filesystem
with hard links such as NTFS. Keep the receipt. A changed installed file
blocks removal and updates. Compare it to the original before restoring it.

Run `python -B kingfisher/manage.py check-deps --runner D:\VODKA` to check the runner
before building or to diagnose an existing installation. It checks the VODKA
executable, VISE bundle version and entry DLLs, target profile and native map,
VFS, textures, Menu, Luau and the libraries imported by the perch map. It also
checks the plugin, script and VFS directory settings, VFS switches and texture conflicts.
Setup runs the same checks before building. Use `check-log` after a visible
spawn to confirm VISE texture reads in the current session.

Run `python dist/Kingfisher/manage.py doctor --runner D:\VODKA --game "D:\Games\GTA VI"` to check a
fresh runner. Add `--grid` if you plan to include the Progress tile.
For a controlled update, build the next version and run its manager with
`update`. Changes to the ASI and the two Luau files can be hot-loaded.
The updater also accepts the exact transition from the title-only Birds card
to the same-size bilingual card. It checks both file hashes and leaves the
installed picture alone. Exit Progress before using the VFS rescan.
Changed .dgtex files, model registrations, shared tables or a different grid
selection need an offline reinstall. Check the loaded version in `vise.log`
after **Reload Eligible Plugins**. Verify texture reads separately with
`check-log`. The VFS menu provides **Rescan mods/ & mods/stream/** for
compatible loose assets. A rescan alone does not confirm adoption of cached data.

## Incremental assets

The runner must be independent of the game folder. VISE registers the fish
as a separate drawable and map type. The ASI adds one row to each of ten
live population sets and restores its slots on unload. No ambient population
file or stock prop is mounted. Close VODKA once to migrate the old two files.
The manager backs up and removes only files matching the old receipt.

The build saves seven validated inputs under
`%LOCALAPPDATA%/GrandBirdWatch/tables/1.0.2.1` for this user. Only
`deltas/*.json` go into the package for these tables. On a fresh install
the installer applies each delta and checks the resulting SHA-256.
A matching installed table can be reused during an update without the cache.
VISE 0.9.x still reads six merged loose files and an optional merged Progress
dataset through VFS. These paths remain exclusive.

## Offline Windows installer

Publishers can turn a prepared local build into a self-contained offline ZIP.
At packaging time, the builder verifies and applies the table deltas using
its local cache, then bundles the resulting VFS files and their checksums.
The end user needs VODKA and VISE for the game, and can launch the installer
without a build tool, network connection, or table cache.

Download the [CPython 3.12.10 Windows embeddable package (64-bit)](https://www.python.org/downloads/release/python-31210/)
to `build/deps/python-3.12.10-embed-amd64.zip`, then run:

```powershell
$embed = 'build/deps/python-3.12.10-embed-amd64.zip'
$version = (Get-Content -LiteralPath VERSION -Raw).Trim()
python -B installer/build.py --python-embed $embed --output "dist/Grand-Bird-Watch-$version-local-setup.zip" --local-package dist/Kingfisher
```

Extract the ZIP outside the game, close VODKA, and open **Install Grand Bird Watch.cmd**.
Use `--no-grid` if you want to skip the Progress card on first install. When a
Kingfisher receipt already exists, the launcher uses the normal update checks.

Use `--launcher-only` to create a separate installer for an existing local build.
The complete offline ZIP contains game-derived files for private use.

## Publishing

For GitHub Releases, publish the source ZIP. Players build and install from it with
`Setup.ps1`. The local `dist/Kingfisher` contains rebuilt data from the player's game.
Publish only the tracked source tree. Run the installer tests and review
`git ls-files` before creating a source release. Exclude generated assets,
archives, map coordinates, tools, photos, private recordings and local logs.
Keep the two licensed XC excerpts and their attribution notes. The GPL
license applies to project code. See [notices](../THIRD_PARTY.md) for
separately licensed material.

```powershell
git archive --format=zip --prefix=Kingfisher/ -o ../Kingfisher-source.zip HEAD
```
