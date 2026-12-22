"""Install a prepared Grand Bird Watch package using the bundled Python runtime."""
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
            if (candidate / "vodka.exe").is_file():
                return k.outside_game(candidate)
        raw = input("Paste the folder containing vodka.exe and press Enter: ").strip().strip('"')
        k.require(raw, "Choose the VODKA runner folder.")
        path = Path(raw)
    return k.outside_game(path.resolve(strict=True))


def choose_game(path, runner):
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
    ap.add_argument("action", nargs="?", choices=("install", "check-deps", "check", "remove"),
                    default="install")
    ap.add_argument("--runner", type=Path, help="Folder containing vodka.exe")
    ap.add_argument("--game", type=Path, help="Original GTA VI folder, for the stock texture pool")
    ap.add_argument("--package", type=Path, default=APP.parent / "package",
                    help="Prepared Grand Bird Watch package folder")
    ap.add_argument("--no-grid", action="store_true", help="Skip the Progress card on first install")
    args = ap.parse_args()

    try:
        k.require(os.name == "nt", "Use the Windows x64 VODKA runner.")
        runner = choose_runner(args.runner)
        if args.action != "install":
            k.manage(args.action, runner)
            return
        package = k.outside_game(args.package)
        k.require((package / k.MANIFEST).is_file(),
                  "This installer needs a prepared Grand Bird Watch package. Keep the package folder next to "
                  "the launcher, or pass --package with the path to an existing local build.")
        k.runner_ready(runner)
        game = choose_game(args.game, runner)
        action = "update" if os.path.lexists(k.checked(runner, k.RECEIPT)) else "install"
        k.manage(action, runner, package, grid=not args.no_grid, game=game)
        k.manage("check", runner, game=game)
        print("Open Grand Bird Watch from F4 > Extensions & Custom Menus in story mode.")
    except (OSError, ValueError, subprocess.CalledProcessError, EOFError) as error:
        sys.exit(f"Grand Bird Watch: {error}")


if __name__ == "__main__":
    main()
