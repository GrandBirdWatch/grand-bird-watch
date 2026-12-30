"""Install Grand Bird Watch using the bundled Python runtime."""
import argparse
import os
from pathlib import Path
import subprocess
import sys

# Embedded Python runs in isolated mode and leaves the script folder off sys.path.
APP = Path(__file__).resolve().parent
sys.path.insert(0, str(APP))
import manage as k


def choose_runner(path):
    if path is None:
        for candidate in (APP.parent, APP.parent.parent, Path.cwd()):
            if any((candidate / exe).is_file() for exe in k.HOSTS):
                return k.outside_game(candidate)
        raw = input("Paste the folder containing vodka.exe or LMB larp.exe and press Enter: ").strip().strip('"')
        k.require(raw, "Choose the VODKA or LMB runner folder.")
        path = Path(raw)
    return k.outside_game(path.resolve(strict=True))


def choose_game(path, runner):
    if path is None and k.runner_exe(runner) == "larp.exe":
        path = k.lmb_game_root(runner)
    if path is None and any((folder / "data/ttdb").is_dir() for folder in (runner, runner.parent / "game")):
        return None
    if path is None:
        raw = input("Paste the original GTA VI folder and press Enter: ").strip().strip('"')
        k.require(raw, "Choose the GTA VI folder.")
        path = Path(raw)
    game = path.resolve(strict=True)
    k.require((game / "game_scarlett_master.exe").is_file(), f"Missing game executable in {game}")
    k.require(not runner.is_relative_to(game), "Place the runner outside the GTA VI folder.")
    return game


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("action", nargs="?", choices=("install", "check-deps", "check", "check-log",
                                                  "check-hot", "hot", "hot-models", "remove"),
                    default="install")
    ap.add_argument("--runner", type=Path, help="Folder containing vodka.exe or LMB larp.exe")
    ap.add_argument("--game", type=Path, help="Original GTA VI folder, for the stock texture pool")
    ap.add_argument("--package", type=Path, default=APP.parent / "package",
                    help="Override the bundled package directory")
    ap.add_argument("--no-grid", action="store_true", help="Skip the Progress card on first install")
    args = ap.parse_args()

    try:
        k.require(os.name == "nt", "Use a Windows x64 VODKA or LMB runner.")
        runner = choose_runner(args.runner)
        if args.action != "install":
            k.manage(args.action, runner, args.package, game=args.game)
            return
        package = k.outside_game(args.package)
        k.require(package.is_dir(),
                  "No bundled resources found. Extract the entire offline ZIP, or use --package with "
                  "an existing build when using the launcher-only ZIP.")
        k.package_manifest(package)
        k.runner_ready(runner)
        game = choose_game(args.game, runner)
        action = "hot" if os.path.lexists(k.checked(runner, k.RECEIPT)) else "install"
        k.manage(action, runner, package, grid=not args.no_grid, game=game)
        k.manage("check", runner, game=game)
        print("Open Grand Bird Watch from F4 > Extensions & Custom Menus in story mode.")
    except (OSError, ValueError, subprocess.CalledProcessError, EOFError) as error:
        sys.exit(f"Grand Bird Watch: {error}")


if __name__ == "__main__":
    main()
