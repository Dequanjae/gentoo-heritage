"""Gentoo Heritage Portage planner. No Portage writes in plan or preflight."""
import argparse
import os
import platform
import re
import shlex
import shutil
import subprocess as sp
import sys
import tempfile
from pathlib import Path

GROUPS = {
    'core': """dev-vcs/git virtual/pkgconfig x11-base/xorg-server x11-apps/xinit
        x11-apps/xrdb x11-apps/xsetroot x11-libs/libX11
        x11-libs/libXft x11-libs/libXrender x11-libs/libXinerama x11-libs/libXcursor
        x11-libs/libXext dev-libs/glib media-libs/libwebp[png]
        sys-apps/dbus x11-misc/picom x11-misc/wmctrl x11-misc/xdotool
        x11-misc/rofi x11-misc/i3lock x11-misc/xfe x11-terms/st
        media-fonts/dejavu x11-themes/adwaita-icon-theme x11-misc/xdg-utils""".split(),
    'apps': 'kde-apps/ark media-gfx/gimp x11-misc/arandr media-sound/pavucontrol gnome-extra/nm-applet lxde-base/lxappearance'.split(),
    'gaming': ['games-util/steam-launcher'],
    'development': ['dev-build/cmake','app-alternatives/ninja','dev-debug/gdb'],
    'login': ['x11-misc/lightdm','x11-misc/lightdm-gtk-greeter'],
    'fetch': ['app-misc/fetch'],
    'appearance': ['lxde-base/lxappearance'],
}
BROWSERS = {'none':None,'firefox':'www-client/firefox-bin','chrome':'www-client/google-chrome',
            'vivaldi':'www-client/vivaldi','flatpak':'sys-apps/flatpak'}
MODES = [*GROUPS,'complete','all','browser']
CONF = Path('/etc/portage')
BACKUPS = Path('/var/backups/gentoo-heritage')
FOX = 'x11-libs/fox:1.6'
XFE = 'x11-misc/xfe'
# Exclude boot components even if a driver requests an update.
COMMON = ['emerge','--ignore-default-opts','--color=n','--verbose','--nospinner',
          '--changed-use','--autounmask-write=n','--autounmask-continue=n','--exclude',
          'sys-kernel/* sys-boot/*']
ENV = dict(os.environ, LC_ALL='C', NOCOLOR='true')
LOG = None

def report(message):
    print(message,flush=True)
    if LOG:
        print(message,file=LOG,flush=True)

def query(*args):
    try:
        r=sp.run(args,capture_output=True,text=True,errors='replace',env=ENV,timeout=12)
        return r.stdout.strip() if r.returncode==0 else ''
    except (OSError,sp.TimeoutExpired):
        return ''

def run(args,live=False):
    report('$ '+shlex.join(args))
    with sp.Popen(args,stdout=sp.PIPE,stderr=sp.STDOUT,text=True,errors='replace',env=ENV) as p:
        if live:
            import codecs
            decoder=codecs.getincrementaldecoder('utf-8')('replace')
            tail=''
            while True:
                chunk=os.read(p.stdout.fileno(),8192)
                if not chunk:break
                msg=decoder.decode(chunk)
                print(msg,end='',flush=True)
                if LOG:print(msg,end='',file=LOG,flush=True)
                tail=(tail+msg)[-150000:]
            return p.wait(),tail
        lines=[]
        for line in p.stdout:
            if LOG: print(line,end='',file=LOG,flush=True)
            lines.append(line)
        return p.wait(),''.join(lines)

def confirm(prompt):
    try:return input(prompt+' [y/N] ').strip().lower() in ('y','yes')
    except EOFError:return False

def selection(mode,browser):
    names=['core','apps','gaming','development','login'] if mode in ('all','complete') else [mode]
    jobs={}
    for name in names:
        if name=='browser':continue
        if name=='core': jobs['core']=GROUPS[name]
        else:
            for atom in GROUPS[name]:jobs[atom]=[atom]
    if BROWSERS[browser]:jobs[BROWSERS[browser]]=[BROWSERS[browser]]
    return jobs

def inspect():
    info=query('portageq','envvar','ARCH')
    profile=(CONF/'make.profile').resolve()
    init=Path('/proc/1/comm')
    pid=init.read_text().strip() if init.is_file() else 'unavailable'
    openrc=Path('/run/openrc').exists() or bool(shutil.which('rc-service'))
    report(f'Profile {profile} | arch {info} / {platform.machine()} | PID 1 {pid} | OpenRC {openrc}')
    for target in ('/', '/var/tmp', '/home'):
        if Path(target).exists():
            free=shutil.disk_usage(target).free/2**30
            report(f'{target} free {free:.1f} GiB'+(' (low space, review build requirements)' if free<10 else ''))
    if Path('/proc/meminfo').exists():
        report(' | '.join(l for l in Path('/proc/meminfo').read_text().splitlines()
                        if l.startswith(('MemTotal:', 'MemAvailable:', 'SwapTotal:'))))
    for host in ('github.com','distfiles.gentoo.org'):
        dns=query('getent','ahosts',host)
        net=query('curl','-IsS','--max-time','8','https://'+host) if dns else ''
        if dns and not net:
            net=query('python3','-c',
                'import urllib.request,sys;print(urllib.request.urlopen(sys.argv[1],timeout=6).status)',
                'https://'+host)
        report(f'{host} DNS {bool(dns)} HTTPS {"reachable" if net else "unconfirmed (offline/chroot?)"}')
    if 'desktop' not in str(profile): report('Check that the selected profile supports an X11 desktop.')
    flags=query('portageq','envvar','USE').split()
    if 'X' not in flags:report('Global X flag not detected. Review effective Xft, Xorg and Qt USE flags.')
    if not Path('/dev/dri').exists():report('No /dev/dri. Verify graphics devices, permissions and target mounts before startx.')
    for item in ['Xorg','startx','git','make','cc','pkg-config','dbus-run-session','loginctl','nmcli']:
        report(item+' '+(shutil.which(item) or 'missing before install'))
    if openrc:
        for srv in ('dbus','elogind','NetworkManager'):
            report(f'{srv}: '+(query('rc-service',srv,'status') or 'not running or unavailable in chroot'))
        if not shutil.which('loginctl'):
            report('Check OpenRC seat access with loginctl and emerge -pv sys-auth/elogind. No services will be enabled.')
    video=query('portageq','envvar','VIDEO_CARDS').split()
    inputs=query('portageq','envvar','INPUT_DEVICES').split()
    report(f'VIDEO_CARDS={video} INPUT_DEVICES={inputs}')
    gpus=[]
    for device in Path('/sys/bus/pci/devices').glob('*'):
        try:
            if not (device/'class').read_text().startswith('0x03'):continue
            vendor=(device/'vendor').read_text().strip()
            driver=(device/'driver').resolve().name if (device/'driver').exists() else 'unbound'
            gpus.append(vendor)
            report(f'Display {device.name} vendor {vendor} driver {driver}')
        except OSError:continue
    if not gpus:report('No PCI display data. Check /sys in the target environment.')
    if 'libinput' not in inputs: report('Review INPUT_DEVICES="libinput" and x11-drivers/xf86-input-libinput.')
    if '0x10de' in gpus or 'nvidia' in video:
        if 'nvidia' not in video:report('NVIDIA detected. Review VIDEO_CARDS="nvidia" for the proprietary driver.')
        report('Running kernel '+platform.release()+' | NVIDIA module '+('loaded' if Path('/sys/module/nvidia').exists() else 'not loaded here'))
        uses=[p.read_text().split() for p in Path('/var/db/pkg/x11-drivers').glob('nvidia-drivers-*/USE')]
        report('NVIDIA installed X/dist-kernel flags: '+str([f for f in ('X','dist-kernel') if any(f in u for u in uses)]))
        if not uses:report('Driver missing. Review emerge -pv x11-drivers/nvidia-drivers separately.')
        elif not {'X','dist-kernel'}<=set(uses[-1]):
            report('For gentoo-kernel-bin review package.use: x11-drivers/nvidia-drivers X dist-kernel. Driver changes are manual.')
    for feature in ('elogind','xf86-input-libinput','xorg-server','gentoo-kernel-bin'):
        found=list(Path('/var/db/pkg').glob('*/'+feature+'-[0-9]*'))
        report(feature+': '+(', '.join(p.name for p in found) or 'not installed'))
    import pwd
    user=os.environ.get('SUDO_USER') or os.environ.get('DOAS_USER') or os.environ.get('HERITAGE_TARGET_USER')
    home=Path(pwd.getpwnam(user).pw_dir) if user else Path.home()
    report('Existing configuration in '+str(home)+': '+', '.join(str(p) for p in
        ('.xinitrc','.config/sxwmrc','.config/heritage','.local/share/heritage','.config/picom','.config/gtk-3.0')
        if (home/p).exists()))
    if info!='amd64':report('Outside the amd64 target. Automatic keyword exceptions disabled.')
    return info

def target(root,kind):
    folder=root/kind
    file=folder/'heritage'
    if folder.is_symlink() or file.is_symlink() or (folder.exists() and not folder.is_dir()) or (file.exists() and not file.is_file()):
        raise ValueError(f'{folder} requires manual review (expected a directory and regular heritage file)')
    return file

def additions(root,changes):
    delta={}
    for kind,lines in changes.items():
        path=target(root,kind)
        existing=path.read_text().splitlines() if path.exists() else []
        tokens={}
        for row in existing:
            fields=row.split('#')[0].split()
            if fields:tokens.setdefault(fields[0],set()).update(fields[1:])
        for row in lines:
            atom,*values=row.split()
            missing=[v for v in values if v not in tokens.get(atom,set())]
            if missing:
                if any('-'+v in tokens.get(atom,set()) for v in missing):
                    raise ValueError(f'Explicitly disabled flag in {path}. Review {row} manually.')
                delta.setdefault(kind,[]).append(' '.join([atom,*missing]))
                tokens.setdefault(atom,set()).update(missing)
    return delta

def commit_config(root,changes,backups):
    delta=additions(root,changes)
    if not delta:return
    backup=Path(tempfile.mkdtemp(prefix='portage-',dir=backups))
    originals={}
    for kind in delta:
        path=target(root,kind)
        originals[kind]=path.exists()
        if path.exists():shutil.copy2(path,backup/kind)
        else:(backup/(kind+'.absent')).touch()
    report('Portage backups: '+str(backup))
    written=[]
    try:
        for kind,rows in delta.items():
            path=target(root,kind)
            path.parent.mkdir(exist_ok=True)
            with tempfile.TemporaryDirectory(dir=path.parent) as temp:
                draft=Path(temp)/'draft'
                if originals[kind]:shutil.copy2(path,draft)
                with draft.open('a') as f:
                    f.write('\n# Gentoo Heritage\n'+'\n'.join(rows)+'\n')
                if originals[kind]:
                    meta=path.stat()
                    os.chown(draft,meta.st_uid,meta.st_gid)
                else:draft.chmod(0o644)
                os.replace(draft,path)
                written.append(kind)
    except BaseException:
        for kind in reversed(written):
            path=target(root,kind)
            if originals[kind]:shutil.copy2(backup/kind,path)
            else:path.unlink()
        raise

def recommendations(output,arch):
    """Only allow listed keyword/USE changes and exact version license requests."""
    changes={}
    def add(kind,row):
        if row not in changes.setdefault(kind,[]):changes[kind].append(row)
    section=''
    for line in output.splitlines():
        low=line.lower()
        if 'following' in low and 'changes' in low:
            section=next((s for s in ['license','keyword','use'] if s in low),'')
            continue
        if line.startswith('#') or not line.strip():continue
        fields=line.split()
        atom=fields[0]
        if section=='license' and atom.startswith('>='):
            # Limit even open-ended Portage proposals to the named version.
            atom=atom[1:]
            fields[0]=atom
        if section=='license' and re.fullmatch(r'=[\w+.-]+/[\w+.-]+-\d[\w.+-]*',atom) and len(fields)>1 and all(re.fullmatch(r'[\w][\w.+-]*',v) for v in fields[1:]):
            add('package.license',' '.join(fields))
        if section=='use' and re.fullmatch(r'[<>=~]*media-libs/libwebp-\d[\w.+-]*',atom) and 'png' in fields[1:]:
            add('package.use','media-libs/libwebp png')
        for pkg,pattern in [(XFE,r'x11-misc/xfe-\d'),(FOX,r'x11-libs/fox-1\.6(?:\.|-r|\s|:|$)')]:
            if not re.search(pattern,line):continue
            if arch=='amd64' and (('masked by: ~amd64 keyword' in line and 'package.mask' not in line) or
                 (section=='keyword' and '~amd64' in fields and atom.startswith(('=','~','>')))):
                add('package.accept_keywords',pkg+' ~amd64')
            if pkg==FOX and ((section=='use' and set(fields[1:]) & {'png','truetype'}) or
                    re.search(r'\-(?:png|truetype)\b',line) or 'Change USE:' in line):
                add('package.use',FOX+' png truetype')
    return changes

def pretend(atoms,trial=None,advice=False,nodeps=False):
    args=COMMON+['--pretend']
    if trial:args+=['--config-root='+str(trial)]
    if nodeps:args+=['--nodeps']
    args+=['--autounmask=y','--autounmask-keep-masks=y','--autounmask-license=y',
           '--autounmask-use=y'] if advice else ['--autounmask=n']
    return run(args+atoms)

def reason(output):
    lines=[s.strip() for s in output.splitlines() if s.strip()]
    key=re.compile(r'!!!|masked by|no ebuilds|failed|error:|required by|license changes|USE changes|keyword changes|conflict|REQUIRED_USE',re.I)
    matched=[s for s in lines if key.search(s) or s.startswith(('>=','='))]
    for index,line in enumerate(lines):
        if 'circular dependencies:' in line:
            return '\n'.join(lines[index:index+18]+matched[-5:])
    return '\n'.join((matched or lines)[-14:]) or 'No output received'

def trial_root(base):
    dst=base/'etc/portage'
    shutil.copytree(CONF,dst,symlinks=True)
    # Relative make.profile links must still point into the real repository.
    for item in dst.rglob('*'):
        if item.is_symlink():
            resolved=(CONF/item.relative_to(dst)).resolve()
            item.unlink()
            item.symlink_to(resolved)
    return dst

def propose(jobs,arch):
    changes={}
    with tempfile.TemporaryDirectory(prefix='heritage-plan-') as tmp:
        base=Path(tmp)
        dst=trial_root(base)
        probes=[]
        if 'core' in jobs and arch=='amd64':
            probes=[[XFE],[FOX+'[png,truetype]']]
        for step in range(4):
            new={}
            for atoms in probes+list(jobs.values()):
                code,out=pretend(atoms,base,True,atoms in probes)
                if code or 'changes' in out.lower():
                    for kind,rows in recommendations(out,arch).items():
                        new.setdefault(kind,set()).update(rows)
                if code:report(reason(out))
            delta={}
            for kind,rows in new.items():
                try:
                    delta.update(additions(dst,{kind:sorted(rows)}))
                except ValueError as error:
                    # A policy file can be unmanaged or have explicit overrides.
                    # Let the final solver decide which jobs really need it.
                    report(f'Manual review for {kind}: {error}. Skipping {sorted(rows)}')
            if not delta:break
            for kind,lines in delta.items():
                changes.setdefault(kind,[]).extend(lines)
                p=target(dst,kind)
                p.parent.mkdir(exist_ok=True)
                with p.open('a') as f:f.write('\n'+'\n'.join(lines)+'\n')
        ready=resolve(jobs,base)
        return changes,ready

def resolve(jobs,trial=None):
    ready={}
    for name,atoms in jobs.items():
        code,out=pretend(atoms,trial)
        if code and name=='core' and trial:
            # A missing atom can cause the combined solver to stop at its first error.
            for atom in atoms:
                rc,detail=pretend([atom],trial,nodeps=True)
                if rc:report('Direct requirement '+atom+' failed: '+reason(detail))
        if code:
            report(f'BLOCKED {name} (exit {code})\n'+reason(out))
            if name=='games-util/steam-launcher':report('Verify Steam overlay, multilib and licenses. Gaming can be skipped.')
            if name=='app-misc/fetch':report('Check whether GURU is configured for fetch.')
            report('Review: '+shlex.join(['emerge','-pv','--autounmask-write=n',*atoms]))
        else:
            ready[name]=atoms
            for line in out.splitlines():
                if line.startswith('Total:'):report(name+' '+line)
    if len(ready)>1:
        union=list(dict.fromkeys(a for group in ready.values() for a in group))
        code,out=pretend(union,trial)
        if code:
            report('Combined plan conflict. Checking each optional addition against the accepted plan.\n'+reason(out))
            accepted={}
            for name,atoms in ready.items():
                combined=[a for group in accepted.values() for a in group]+atoms
                code,out=pretend(combined,trial)
                if not code:accepted[name]=atoms
                else:report('Incompatible '+name+'\n'+reason(out))
            ready=accepted
    return ready

def execute(jobs,options):
    arch=inspect()
    changes,ready=propose(jobs,arch)
    if 'package.accept_keywords' in changes:
        report('Only testing (~amd64) candidates were detected for the listed packages. '
               'These exceptions permit future testing versions of just those atoms. '
               'Global stable keywords remain unchanged.')
    if 'package.use' in changes:
        report('XFE needs FOX 1.6 with PNG and TrueType support. These flags apply to that slot only.')
    report('Proposed changes (tested against a temporary copy of /etc/portage):')
    if not changes:report('No supported automatic changes needed.')
    for kind,rows in changes.items():
        report(str(CONF/kind/'heritage')+'\n'+'\n'.join(rows))
    report('Resolvable after proposals: '+(', '.join(ready) or 'none'))
    report('Blocked: '+(', '.join(k for k in jobs if k not in ready) or 'none'))
    if options.command=='preflight':
        report('Preflight only. No changes applied.')
        return 1 if 'core' in jobs and 'core' not in ready else (2 if len(ready)!=len(jobs) else 0)
    if 'core' in jobs and 'core' not in ready:return 1
    if not ready:return 2
    approved={}
    for kind,lines in changes.items():
        if kind=='package.license':
            for line in lines:
                if confirm('Accept these licenses for this exact version only: '+line+'?'):
                    approved.setdefault(kind,[]).append(line)
        elif confirm(f'Append the listed entries to {kind}/heritage?'):
            approved[kind]=lines
    if approved:
        BACKUPS.mkdir(parents=True,mode=0o700,exist_ok=True)
        commit_config(CONF,approved,BACKUPS)
    ready=resolve(jobs)
    report('Final dependency check completed: '+(', '.join(ready) or 'none'))
    failed=[k for k in jobs if k not in ready]
    if 'core' in failed:
        report('Core still blocked. No packages installed. Review the errors and rerun the plan.')
        return 1
    done=[]
    for name,atoms in ready.items():
        report('Stage '+name)
        code,out=run(COMMON+['--autounmask=n','--ask','--ask-enter-invalid']+atoms,True)
        if code:
            failed.append(name)
            report(f'FAILED {name} exit {code}\n'+reason(out))
            report('Check: '+shlex.join(['emerge','-pv',*atoms]))
            if name=='core':
                report('Stopped before all optional stages.')
                return 1
            if 'Quitting' in out:break
        else:done.append(name)
    report('Completed: '+(', '.join(done) or 'none'))
    report('Failed or skipped: '+(', '.join(k for k in jobs if k not in done) or 'none'))
    if options.browser=='flatpak':
        report('Run as your desktop user after boot: flatpak install --user flathub org.chromium.Chromium (requires Flathub).')
    if 'x11-misc/lightdm' in done:report('Login packages only. No display manager enabled. Test startx first.')
    return 2 if failed else 0

def main():
    global LOG
    parser=argparse.ArgumentParser()
    parser.add_argument('command',choices=['plan','preflight','system'])
    parser.add_argument('mode',choices=MODES,nargs='?',default='core')
    parser.add_argument('--browser',choices=BROWSERS,default='none')
    parser.add_argument('--with-core',action='store_true')
    parser.add_argument('--add', action='append', default=[], choices=list(GROUPS),
                        help='Include another package group. May be repeated.')
    args=parser.parse_args()
    jobs=selection(args.mode,args.browser)
    for extra in args.add:
        jobs.update(selection(extra,'none'))
    if args.with_core or 'core' in jobs:
        jobs={'core':GROUPS['core'],**jobs}
    if not jobs:parser.error('Choose --browser firefox|chrome|vivaldi|flatpak for browser mode')
    if args.command=='plan':
        for name,atoms in jobs.items():print(*atoms)
        return 0
    if os.getuid() or not Path('/etc/gentoo-release').is_file() or not shutil.which('emerge'):
        print('Use root inside the Gentoo target with Portage available.',file=sys.stderr)
        return 1
    folder=Path('/var/log/gentoo-heritage')
    folder.mkdir(parents=True,exist_ok=True,mode=0o700)
    LOG=tempfile.NamedTemporaryFile(mode='w',dir=folder,prefix='install-',suffix='.log',delete=False)
    log=LOG.name
    report('Detailed log: '+str(log))
    try:
        return execute(jobs,args)
    except (OSError,ValueError,sp.SubprocessError) as error:
        report('Stopped: '+str(error))
        return 1
    except KeyboardInterrupt:
        report('Interrupted. Review the log before retrying.')
        return 130
    finally:
        report('Log: '+str(log))
        report('Rerun: sudo bash install.sh '+shlex.join(sys.argv[1:]))
        LOG.close()

if __name__=='__main__':sys.exit(main())
