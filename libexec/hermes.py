"""Install the Nous Research Hermes Desktop x86_64 AppImage without running it."""
from html.parser import HTMLParser
from http.client import HTTPException
import os
from pathlib import Path
import platform
import re
import tempfile
from urllib.parse import urljoin, urlsplit
from urllib.request import HTTPRedirectHandler, build_opener

HOST = 'hermes-assets.nousresearch.com'
CANARY = 'https://' + HOST + '/releases/canary/index.html'
LIMIT = 3 * 1024**3

def official(url):
    parts = urlsplit(url)
    return parts.scheme == 'https' and parts.netloc == HOST

class OfficialRedirects(HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        if not official(newurl):
            raise ValueError('Unexpected Hermes download host. Use a trusted local file.')
        return super().redirect_request(req, fp, code, msg, headers, newurl)

class Downloads(HTMLParser):
    def __init__(self):
        super().__init__()
        self.links = set()

    def handle_starttag(self, tag, attrs):
        if tag != 'a':
            return
        url = urljoin(CANARY, dict(attrs).get('href') or '')
        # Exclude the lightweight build, other platforms and unrelated page links.
        if official(url) and re.fullmatch(
                r'/releases/tag/canary[\w.-]+/HermesBundled-[\w.+-]+-linux-x86_64\.AppImage',
                urlsplit(url).path):
            self.links.add(url)

def download(opener):
    page = Downloads()
    with opener.open(CANARY, timeout=30) as response:
        page.feed(response.read(2**20).decode('utf-8'))
    if len(page.links) != 1:
        raise ValueError('Could not identify one official x64 bundle. Import a trusted local file instead.')
    url = page.links.pop()
    print('Downloading', url, flush=True)
    return opener.open(url, timeout=120)

def stage(source, target, expected):
    header = source.read(64)
    if (len(header) != 64 or header[:6] != b'\x7fELF\x02\x01' or
            header[8:11] != b'AI\x02' or header[18:20] != b'\x3e\x00'):
        raise ValueError('Expected a Linux x86_64 type 2 AppImage.')
    if not 64 < expected <= LIMIT:
        raise ValueError('Invalid or missing AppImage size. Try a trusted local file.')
    target.write(header)
    while chunk := source.read(1024**2):
        if target.tell()+len(chunk) > expected:
            raise ValueError('Hermes download exceeds its advertised length.')
        target.write(chunk)
    if target.tell() != expected:
        raise ValueError('Incomplete Hermes AppImage. The existing version was left in place.')

def launcher(binary):
    # Desktop Entry string escaping is applied after Exec argument quoting.
    arg = str(binary)
    if any(c in arg for c in '\n\r\t'):
        raise ValueError('Unsupported control character in home path.')
    arg = re.sub(r'([\\"$`])', r'\\\1', arg).replace('%','%%').replace('\\','\\\\')
    return f'''[Desktop Entry]
Type=Application
Name=Hermes Desktop
Comment=Nous Research Hermes Agent
Exec="{arg}"
Icon=applications-utilities
Terminal=false
Categories=Utility;
Keywords=Hermes;Agent;Nous;
'''

def install():
    if platform.machine() not in ('x86_64','amd64'):
        raise ValueError('Heritage currently supports Hermes AppImages for amd64 only.')
    print('Hermes Desktop from Nous Research.', CANARY)
    print('Canary is a preview and shares ~/.hermes with Stable. Back up your data first.')
    choice = os.environ.get('HERITAGE_HERMES_APPIMAGE') or input(
        'Enter a trusted .AppImage path, type canary to download the nightly, or Enter to skip: ').strip()
    if not choice:
        return False
    folder = Path.home()/'Applications'/'Gentoo-Heritage'
    data = Path(os.environ.get('XDG_DATA_HOME') or Path.home()/'.local/share')
    if not data.is_absolute():
        raise ValueError('XDG_DATA_HOME must be absolute.')
    apps = data/'applications'
    binary = folder/'Hermes-Desktop.AppImage'
    entry = apps/'heritage-hermes.desktop'
    folder.mkdir(parents=True,exist_ok=True)
    apps.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(dir=folder) as tmp, tempfile.TemporaryDirectory(dir=apps) as meta:
        image = Path(tmp)/binary.name
        desktop = Path(meta)/entry.name
        desktop.write_text(launcher(binary),encoding='utf-8')
        with image.open('wb') as out:
            if choice == 'canary':
                try:
                    with download(build_opener(OfficialRedirects())) as response:
                        stage(response,out,int(response.headers.get('Content-Length',0)))
                except HTTPException as exc:
                    raise OSError('Hermes download failed') from exc
            else:
                path = Path(choice).expanduser()
                if path.suffix.lower() != '.appimage' or not path.is_file():
                    raise ValueError('Supply a trusted Hermes Desktop .AppImage file.')
                with path.open('rb') as source:
                    stage(source,out,os.fstat(source.fileno()).st_size)
        image.chmod(0o755)
        os.replace(image,binary)
        os.replace(desktop,entry)
    print('Open Hermes Desktop from All applications.')
    return True
