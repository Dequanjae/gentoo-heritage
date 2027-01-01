"""Per-user AppImages and Flatpaks. Keep the vendor and Flathub trust prompts interactive."""
import os
from pathlib import Path
import shutil
import subprocess
import sys
import hermes

APPS = ('chromium','steam','photon','amethyst','hermes')
FLATHUB = 'https://flathub.org/repo/flathub.flatpakrepo'
AMETHYST = 'https://chrisdkn.github.io/Amethyst-Mod-Manager/amethyst.flatpakrepo'
PHOTON = 'https://www.tenzen.studio/photon/'

def flatpak(action,*args):
    subprocess.run(['flatpak',action,'--user',*args],check=True)

def install(name):
    if name=='photon':
        print('Photon Studio from Tenzen. Download the Intel/AMD Linux Flatpak from',PHOTON)
        path=os.environ.get('HERITAGE_PHOTON_BUNDLE') or input('Path to the downloaded Photon-Studio-*.flatpak bundle: ').strip()
        bundle=Path(path).expanduser()
        if not bundle.is_file() or not bundle.match('Photon-Studio-*.flatpak'):
            raise ValueError('Expected a Photon-Studio-*.flatpak file. Retry with bash install.sh apps photon')
        flatpak('install','--or-update','--bundle',str(bundle.absolute()))
    elif name=='amethyst':
        print('Adding the Amethyst developer repository:',AMETHYST,flush=True)
        flatpak('remote-add','--if-not-exists','modmanager-origin',AMETHYST)
        flatpak('install','--or-update','modmanager-origin','io.github.Amethyst.ModManager//stable')
    else:
        app={'steam':'com.valvesoftware.Steam','chromium':'org.chromium.Chromium'}[name]
        flatpak('install','--or-update','flathub',app)

def main(names):
    if os.geteuid()==0:
        print('Use your regular desktop account.')
        return 1
    if not names:
        print('1 Chromium   2 Steam   3 Photon Studio   4 Amethyst Mod Manager   5 Hermes Desktop (AppImage)')
        items=input('Choose apps by number, all, or Enter to skip: ').replace(',',' ').split()
        names=[APPS[int(n)-1] if n in ('1','2','3','4','5') else n for n in items]
    if not names:return 0
    if names==['all']:names=APPS
    if any(n not in APPS for n in names):
        print('Choose chromium, steam, photon, amethyst, hermes or all.')
        return 64
    failed=[]
    flatpak_ready=None
    for name in dict.fromkeys(names):
        try:
            if name=='hermes':
                if not hermes.install():
                    print('Skipped Hermes Desktop')
                    continue
            else:
                if flatpak_ready is None:
                    flatpak_ready=False
                    if shutil.which('flatpak'):
                        print('Using the user Flathub remote:',FLATHUB,flush=True)
                        flatpak('remote-add','--if-not-exists','flathub',FLATHUB)
                        flatpak_ready=True
                if not flatpak_ready:
                    raise ValueError('Flatpak or Flathub unavailable. Check Flatpak support first.')
                install(name)
            print('Installed or current:',name)
        except (ValueError,OSError,EOFError,subprocess.CalledProcessError) as exc:
            print('Failed:',name,exc,file=sys.stderr)
            failed.append(name)
    if failed:print('Retry with bash install.sh apps',' '.join(failed))
    return 2 if failed else 0

if __name__=='__main__':
    try:sys.exit(main(sys.argv[1:]))
    except (OSError,subprocess.CalledProcessError) as exc:
        print(exc,file=sys.stderr)
        sys.exit(2)
    except (KeyboardInterrupt,EOFError):sys.exit(130)
