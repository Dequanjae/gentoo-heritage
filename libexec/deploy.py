"""Deploy a user-owned session, restoring the previous version on failure."""
from pathlib import Path
import hashlib, os, shutil, tempfile, json, time, argparse
HOME = Path.home().resolve()
STATE = HOME/'.local/state/heritage/backups'
BASE = Path('.local/share/heritage')

def paths(xinit=False,binary=Path("build/sxwm/sxwm")):
    yield binary, Path('.local/bin/heritage-sxwm')
    for src in Path('bin').iterdir():
        if src.name=="__pycache__": continue
        yield src, Path('.local/bin')/src.name
    yield Path('config/sxwmrc'), Path('.config/sxwmrc')
    for src, dst in [('config/sxwm/heritage',BASE/'shell'),
                     ('config/picom',BASE/'picom'),
                     ('personal/icons',BASE/'icons'), ('personal/Wallpaper',BASE/'Wallpaper'),
                     ('personal/cursors',Path('.icons'))]:
        for f in sorted(Path(src).rglob('*')):
            if f.is_file() and '__pycache__' not in f.parts:
                if dst==BASE/'shell' and f.suffix!='.ini': continue
                if f.name=='profile.ini':
                    target=Path('.config/heritage/profile.ini')
                    if not (HOME/target).exists(): yield f,target
                else: yield f,dst/f.relative_to(src)
    if xinit: yield Path('config/session/xinitrc'),Path('.xinitrc')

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

def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def install(xinit,binary,shell=Path("build/heritage-shell"),fetch=None):
    # Record only files that were actually installed. A local customization
    # stays active and the new upstream version is stored in the backup.
    registry=Path('.local/state/heritage/installed.json')
    old=json.loads(dest(registry).read_text()) if dest(registry).exists() else {}
    # v3 predates the registry. Upgrade its exact stock keybinding only.
    old.setdefault('.config/sxwmrc','dd2901b774c6e6bb8b2eb57b9b5fe065f2a5ab6cb19d26e01f3bae924948c99d')
    records=dict(old)
    if not shell.is_file() or not os.access(shell, os.X_OK): raise SystemExit('Build the native shell first')
    plan=list(paths(xinit,binary))
    if fetch:
        if not fetch.is_file() or not os.access(fetch,os.X_OK): raise SystemExit('Invalid Fetch build')
        plan.append((fetch,BASE/'bin/fetch'))
    plan.append((Path('config/heritage-portals.conf'),Path('.config/xdg-desktop-portal/heritage-portals.conf')))
    plan.append((shell,Path('.local/bin/heritage-shell')))
    if not os.access(plan[0][0],os.X_OK): raise SystemExit('Build SXWM first')
    STATE.mkdir(parents=True,mode=0o700,exist_ok=True)
    backup=Path(tempfile.mkdtemp(prefix=time.strftime('%Y%m%d-%H%M%S-'),dir=STATE))
    log=[]
    active=[]
    for src,rel in plan:
        if src.is_symlink() or not src.is_file(): raise ValueError(src)
        target=dest(rel)
        if target.is_dir(): raise IsADirectoryError(target)
        had=target.exists() or target.is_symlink()
        if had and (rel.parts[0] != '.local' or (BASE in rel.parents and (BASE/'shell' not in rel.parents or rel.suffix=='.css'))):
            stock = str(rel)=='.config/sxwmrc' and not target.is_symlink() and digest(target) in (
                '1511e558d0e4aa50ebe21651f249100d2f2c68968adbdc4659710ebe28b96ed0',
                'dd2901b774c6e6bb8b2eb57b9b5fe065f2a5ab6cb19d26e01f3bae924948c99d')
            if not stock and rel.name!='.xinitrc' and (target.is_symlink() or digest(target) not in (old.get(str(rel)),digest(src))):
                copy(src,backup/'incoming'/rel)
                print('Preserved local',rel,'— review',backup/'incoming'/rel)
                continue
        active.append((src,rel))
        records[str(rel)]=digest(src)
        if had: copy(target,backup/'files'/rel)
        log.append([str(rel),had])
    if dest(registry).exists(): copy(dest(registry),backup/'files'/registry)
    log.append([str(registry),dest(registry).exists()])
    (backup/'new-state.json').write_text(json.dumps(records,indent=2))
    active.append((backup/'new-state.json',registry))
    (backup/'manifest.json').write_text(json.dumps(log,indent=2))
    try:
        for src,rel in active:
            target=dest(rel)
            copy(src,target)
            if rel.parent==Path('.local/bin') or rel.name=='.xinitrc':
                target.chmod(0o755)
            if digest(target)!=digest(src):raise IOError(f'Copy verification failed for {rel}')
    except BaseException:
        restore(backup)
        raise
    print('Installed Gentoo Heritage. Roll back with: bash install.sh rollback', __import__('shlex').quote(str(backup)))

if __name__=='__main__':
    if not os.getuid(): raise SystemExit('Use your desktop account')
    parser=argparse.ArgumentParser()
    parser.add_argument('--xinitrc',action='store_true')
    parser.add_argument('--restore',type=Path)
    parser.add_argument('--fetch',type=Path)
    parser.add_argument('--shell',type=Path,default=Path('build/heritage-shell'))
    parser.add_argument('--binary',type=Path,default=Path('build/sxwm/sxwm'))
    args=parser.parse_args()
    if args.restore: restore(args.restore)
    else: install(args.xinitrc,args.binary,args.shell,args.fetch)
