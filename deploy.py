"""Deploy a user-owned session, restoring the previous version on failure."""
from pathlib import Path
import os, shutil, tempfile, json, time, argparse
HOME = Path.home().resolve()
STATE = HOME/'.local/state/heritage/backups'
BASE = Path('.local/share/heritage')

def paths(xinit=False):
    yield Path('build/sxwm/sxwm'), Path('.local/bin/heritage-sxwm')
    for src in Path('bin').iterdir():
        yield src, Path('.local/bin')/src.name
    yield Path('config/sxwmrc'), Path('.config/sxwmrc')
    for src, dst in [('config/sxwm/heritage',BASE/'shell'), ('config/themes',Path('.themes')),
                     ('config/picom',BASE/'picom'), ('config/rofi',BASE/'rofi'),
                     ('personal/icons',BASE/'icons'), ('personal/Wallpaper',BASE/'Wallpaper'),
                     ('personal/cursors',Path('.icons'))]:
        for f in sorted(Path(src).rglob('*')):
            if f.is_file() and '__pycache__' not in f.parts:
                if f.name=='profile.ini':
                    target=Path('.config/heritage/profile.ini')
                    if not (HOME/target).exists(): yield f,target
                else: yield f,dst/f.relative_to(src)
    if xinit: yield Path('xinitrc'),Path('.xinitrc')

def dest(rel):
    if rel.is_absolute() or '..' in rel.parts: raise ValueError(rel)
    path=HOME/rel
    if not path.parent.resolve().is_relative_to(HOME): raise ValueError(path)
    return path

def copy(src,target):
    target.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(dir=target.parent) as tmp:
        new=Path(tmp)/'item'
        shutil.copy2(src,new,follow_symlinks=False)
        os.replace(new,target)

def restore(backup):
    if backup.resolve().parent!=STATE.resolve(): raise ValueError(backup)
    for name,had in reversed(json.loads((backup/'manifest.json').read_text())):
        target=dest(Path(name))
        if had: copy(backup/'files'/name,target)
        else: target.unlink(missing_ok=True)

def install(xinit):
    plan=list(paths(xinit))
    if not os.access(plan[0][0],os.X_OK): raise SystemExit('Build SXWM first')
    backup=STATE/(time.strftime('%Y%m%d-%H%M%S')+'-'+str(os.getpid()))
    backup.mkdir(parents=True, mode=0o700)
    log=[]
    for src,rel in plan:
        if src.is_symlink() or not src.is_file(): raise ValueError(src)
        target=dest(rel)
        if target.is_dir(): raise IsADirectoryError(target)
        had=target.exists() or target.is_symlink()
        if had: copy(target,backup/'files'/rel)
        log.append([str(rel),had])
    (backup/'manifest.json').write_text(json.dumps(log,indent=2))
    try:
        for src,rel in plan:
            target=dest(rel)
            copy(src,target)
            if rel.parent==Path('.local/bin') or rel.name in ('.xinitrc','wallpaper.sh'):
                target.chmod(0o755)
    except BaseException:
        restore(backup)
        raise
    print('Installed Gentoo Heritage. Rollback directory:',backup)

if __name__=='__main__':
    if not os.getuid(): raise SystemExit('Use your desktop account')
    parser=argparse.ArgumentParser()
    parser.add_argument('--xinitrc',action='store_true')
    parser.add_argument('--restore',type=Path)
    args=parser.parse_args()
    if args.restore: restore(args.restore)
    else: install(args.xinitrc)
