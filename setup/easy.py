# Adapted from Enhanced Trucks for Grand Bird Watch from SirReborn/leonida-outfitters @ 597b7e9f407794fe20122b2c9b797ff09f474658
# Copyright (c) 2026 SirReborn. See THIRD_PARTY.md.
import argparse, datetime, os, subprocess, sys
from pathlib import Path
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE); sys.dont_write_bytecode = True
import setup as S
import launcher
import look
from look import say, yes

stages = []

def stage(name, title):
    look.page(name, None if name == 'Choose' else title[0].upper() + title[1:])
    if not look.styled: say(f'\n--- Stage {stages.index(name) + 1} of {len(stages)}: {title} ---')


def window(title, ps):
    """What the player chose in a Windows window, '' when they closed it. No window could open (always so on Linux): what they type."""
    if S.wine():
        say(f'{title}: type or paste the full path, then press Enter. A Linux path is fine.')
        return S.typed_path(input('Path: '))
    ps = ('Add-Type -AssemblyName System.Windows.Forms; [Console]::OutputEncoding=[Text.Encoding]::UTF8; '
          '$o=New-Object Windows.Forms.Form -Property @{TopMost=$true}; ' + ps)
    try:
        r = subprocess.run([os.path.join(os.environ['SystemRoot'], 'System32', 'WindowsPowerShell', 'v1.0', 'powershell.exe'), '-NoProfile', '-STA', '-Command', ps],
                           capture_output=True, text=True, encoding='utf-8', errors='replace',
                           env=dict(os.environ, USERPROFILE=os.getcwd()))
        for l in r.stdout.splitlines():                           # only this line proves that the window was there
            if l.startswith('CHOSEN:'): return l[7:].strip()
    except OSError:
        pass
    return S.typed_path(input(f'{title}\nPaste the full path here: '))


def pick(title):
    """A folder; when a file was typed, the folder it is in."""
    d = window(title, "$d=New-Object Windows.Forms.FolderBrowserDialog; "
               f"$d.Description='{title}'; $r=$d.ShowDialog($o); if($r -eq 'OK'){{'CHOSEN:'+$d.SelectedPath}}elseif($r){{'CHOSEN:'}}")
    return os.path.dirname(d) if os.path.isfile(d) else d


def choose(what, found, title, good, wrong, pick=None):
    """One folder out of `found` (where, path), or one the player picks. good(path) decides if it can be used."""
    pick = pick or globals()['pick']
    uniq = []
    for w, d in found:
        d = os.path.abspath(d)
        if good(d) and not any(S.same(d, x[1]) for x in uniq): uniq.append((w, d))
    if len(uniq) == 1:
        say(f'{what}:\n  {uniq[0][1]}')
        return uniq[0][1]
    elif uniq:
        i = look.ask(f'More than one {what.lower()} was found:', [(d, []) for _, d in uniq] + [('Another folder', [])])
        if i < len(uniq): return uniq[i][1]
    else:
        say(f'{what}: not found by itself.')
    if not S.wine(): say(f'In the window that opens: {title[0].lower() + title[1:]}.')
    while True:
        d = pick(title)
        if not d: raise S.Fail('no folder was chosen')
        d = os.path.abspath(d)
        if good(d): return d
        say(f'  {d}\n  {wrong}')
        if not yes('Choose another folder?'): raise S.Fail('no usable folder was chosen')


def done(t):
    look.page(done=True)
    if look.styled: say('DONE', 'good'); say(t)
    else: say(f'\nDONE. {t}')


def game_folder(mods):
    g = S.find_game(mods)
    found = [g] if g else [('installed', os.path.dirname(p)) for p in S.search_game().get(S.EXE, [])]
    return choose('Game folder', found, 'Choose your GTA VI game folder',
                  S.is_game, f'Choose the original GTA VI 1.0.2.1 folder containing {S.EXE} and its game archives.')


def run(kind):
    parser = argparse.ArgumentParser()
    parser.add_argument('--plain', action='store_true')
    parser.add_argument('--runner', type=Path)
    parser.add_argument('--game', type=Path)
    args = parser.parse_args(sys.argv[2:])
    removing = kind == 'uninstall'
    action = 'Remove' if removing else 'Install'
    stages[:] = ['Folders', action]
    look.steps(*stages)
    stage('Folders', 'your folders')
    mods = Path(launcher.select_launcher('Grand Bird Watch', kind, args.runner, plain=not look.styled))
    # The selected path can differ from the optional command-line hint.
    if args.game:
        args.game = args.game.absolute()
    with launcher.local_workspace(ROOT, mods) as work:
        open_log(kind)
        import install as player
        if not S.valid_root(mods):
            raise S.Fail('Choose an external launcher folder with VISE installed.')
        session = S.session(mods)
        game = None if removing else (args.game or Path(game_folder(str(mods)))).absolute()
        S.setup_subst(game=game, mods=mods, package=ROOT)
        stage(action, 'Grand Bird Watch')
        say('Launcher: ' + str(mods))
        say('Game running. Checking the current VISE session.' if session else 'Installing to disk.' if not removing else 'Removing from disk.')
        with look.no_stop(), look.Bar([1, 3, 2, 1]) as bar:
            def progress(index, message):
                bar.step(index, message)
                S.log(message)
            S.log.echo = lambda t: None
            try:
                result = player.run(Path(ROOT), mods, game, removing, session, progress, work=work)
            finally:
                S.log.echo = say
    done(result + ' (' + mods.name + ')')


def not_done(kind, word, tone, why, advice=''):
    """The end of a run that stopped: why, and what that means for the player's files."""
    if look.styled:
        look.closing(word, tone)
        if why: say(why[0].upper() + why[1:])
    else: say('\n' + ('STOPPED' if word != 'Error' else 'STOPPED by an error') + (f': {why}' if why else '.'))
    if advice: say(advice)


def open_log(kind):
    logpath = os.path.join(ROOT, 'Install.log')
    if os.path.realpath(logpath) != logpath or any(p.is_symlink() or p.is_junction() for p in Path(logpath).parents) or (os.path.exists(logpath) and os.stat(logpath).st_nlink != 1):
        raise S.Fail('Extract the ZIP into a new folder.')
    if any((folder / 'vise_core.dll').exists() or (folder / 'audio.rpf').exists() or
           ((folder / S.EXE).exists() and (folder == Path(ROOT) or
            any((folder / name).exists() for name in ('common.rpf', 'data.rpf'))))
           for folder in Path(logpath).parents):
        raise S.Fail('Extract the ZIP outside the game and launcher folders.')
    try:
        S.log.open(logpath, append=True)
    except OSError as e:
        raise S.Fail('Cannot open Install.log. Extract to a writable folder. ' + str(e)) from e
    S.log.echo = lambda t: None
    S.log(f'---- {kind} {datetime.datetime.now():%Y-%m-%d %H:%M}')
    S.log.echo = say


def main():
    kind = sys.argv[1]
    look.start(plain='--plain' in sys.argv[2:] or S.wine())
    if not look.styled: say('Grand Bird Watch\n==================')
    S.setup_subst()
    try:
        if kind not in ('install', 'uninstall'): raise S.Fail('Use Install.bat or Uninstall.bat.')
        run(kind)
        return 0
    except (S.Fail, ValueError, OSError) as e:
        S.log.echo = lambda t: None
        S.log(f'STOPPED: {e}')
        cancelled = isinstance(e, launcher.Cancelled)
        not_done(kind, 'Stopped.' if cancelled else 'Failed.', 'title' if cancelled else 'warn', str(e), getattr(e, 'advice', ''))
    except (KeyboardInterrupt, EOFError):
        S.log.echo = lambda t: None
        S.log('STOPPED: window closed or Ctrl+C')
        not_done(kind, 'Stopped.', 'title', '')
    except Exception as e:
        import traceback
        S.log.echo = lambda t: None
        S.log(traceback.format_exc())
        not_done(kind, 'Error', 'warn', f'{type(e).__name__}: {e}')
    finally: look.end()
    if S.log.f: say('More detail is in Install.log, in this folder.')
    return 1


if __name__ == '__main__':
    sys.exit(main())
