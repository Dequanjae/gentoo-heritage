import io
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'libexec'))
import apps
import hermes

def fixture():
    header=bytearray(64)
    header[:6]=b'\x7fELF\x02\x01'
    header[8:11]=b'AI\x02'
    header[18]=62
    return bytes(header)+b'fixture only'

class Hermes(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory(prefix='heritage test ')
        self.addCleanup(tmp.cleanup)
        self.home=Path(tmp.name)
        self.source=self.home/'HermesBundled-linux-x86_64.AppImage'
        self.source.write_bytes(fixture())
        self.image=self.home/'Applications/Gentoo-Heritage/Hermes-Desktop.AppImage'
        self.entry=self.home/'data/applications/heritage-hermes.desktop'
        for mock in [patch.dict(os.environ,HOME=tmp.name,XDG_DATA_HOME=str(self.home/'data'),HERITAGE_HERMES_APPIMAGE=str(self.source)),patch.object(os,'geteuid',return_value=1000),patch.object(hermes.platform,'machine',return_value='x86_64')]:
            mock.start()
            self.addCleanup(mock.stop)
    def test_menu_and_update(self):
        with patch('builtins.input',return_value='5'),patch.object(apps.shutil,'which',return_value=None),patch.object(apps,'flatpak') as fp:
            self.assertEqual(apps.main([]),0)
            fp.assert_not_called()
        self.assertTrue(os.access(self.image,os.X_OK))
        self.assertEqual(self.image.read_bytes(),fixture())
        self.assertIn('Exec="'+str(self.image)+'"',self.entry.read_text())
        if shutil.which('desktop-file-validate'):
            subprocess.run(['desktop-file-validate',self.entry],check=True)
        self.source.write_bytes(fixture()+b'updated')
        self.assertTrue(hermes.install())
        self.assertEqual(self.image.read_bytes(),self.source.read_bytes())
        self.assertEqual(len(list(self.entry.parent.glob('*.desktop'))),1)
    def test_reject_bad_input(self):
        self.assertTrue(hermes.install())
        for data in (b'<html>',fixture().replace(b'\x3e\x00',b'\xb7\x00')):
            self.source.write_bytes(data)
            with self.assertRaises(ValueError):hermes.install()
            self.assertEqual(self.image.read_bytes(),fixture())
    def test_canary(self):
        link='/releases/tag/canary.20270101T192859Z-v1.1.3/HermesBundled-1.1.3_canary.20270101T192859Z-linux-x86_64.AppImage'
        page=''.join(f'<a href="{u}">Download</a>' for u in (
            'https://invalid.example'+link,link.replace('x86_64','arm64'),link.replace('Bundled','Light'),link))
        os.environ['HERITAGE_HERMES_APPIMAGE']='canary'
        with patch.object(hermes,'build_opener') as opener:
            for extra in (0,1):
                response=io.BytesIO(fixture())
                response.headers={'Content-Length':str(len(fixture())+extra)}
                opener.return_value.open.side_effect=[io.BytesIO(page.encode()),response]
                if extra:
                    with self.assertRaises(ValueError):hermes.install()
                else:self.assertTrue(hermes.install())
                self.assertEqual(self.image.read_bytes(),fixture())
                self.assertEqual(opener.return_value.open.call_args.args[0],'https://'+hermes.HOST+link)
    def test_optional_failure(self):
        with patch.object(apps.shutil,'which',return_value=None):
            self.assertEqual(apps.main(['steam','hermes']),2)
        self.assertTrue(self.image.is_file())
if __name__=='__main__':unittest.main()
