import contextlib
import io
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch
from types import SimpleNamespace

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'libexec'))
import installer as i

MASK="""!!! All ebuilds that could satisfy "x11-misc/xfe" have been masked.
- x11-misc/xfe-2.1.5::gentoo (masked by: ~amd64 keyword)
- x11-libs/fox-1.6.59::gentoo (masked by: ~amd64 keyword)
"""
USE="""The following USE changes are necessary to proceed:
# required by xfe
>=x11-libs/fox-1.6.59 png truetype
>=other/thing-2 flag
"""
LICENSE="""The following license changes are necessary to proceed:
=www-client/google-chrome-140.0.3 google-chrome
*/* *
=other/pkg-3 **
"""

class Tests(unittest.TestCase):
    def setUp(self):
        tmp=TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root=Path(tmp.name)/'portage'
        self.root.mkdir()
        self.bak=Path(tmp.name)/'backups'
        self.bak.mkdir()
        swap=patch.multiple(i,CONF=self.root,BACKUPS=self.bak,report=lambda msg:None)
        swap.start()
        self.addCleanup(swap.stop)

    def test_native_webp(self):
        advice='The following USE changes are necessary to proceed:\n>=media-libs/libwebp-1.5.0 png jpeg\n'
        self.assertIn('media-libs/libwebp',i.GROUPS['core'])
        self.assertFalse(i.recommendations(advice,'amd64'))
        self.assertFalse(i.recommendations(advice.replace('png','-png'),'amd64'))

    def test_target_feedback(self):
        got=i.recommendations(MASK+USE+LICENSE,'amd64')
        self.assertEqual(got,{'package.accept_keywords':['x11-misc/xfe ~amd64','x11-libs/fox:1.6 ~amd64'],
                              'package.use':['x11-libs/fox:1.6 png truetype'],
                              'package.license':['=www-client/google-chrome-140.0.3 google-chrome']})
        self.assertNotIn('package.accept_keywords',i.recommendations(MASK,'arm64'))
        self.assertFalse(i.recommendations('x11-libs/fox-1.7.2 (masked by: ~amd64 keyword)','amd64'))
        self.assertFalse(i.recommendations('x11-misc/xfe-1 (masked by: package.mask)','amd64'))

    def test_narrow_license(self):
        self.assertEqual(i.recommendations(LICENSE.replace('=www','>=www'),'amd64'),
                         {'package.license':['=www-client/google-chrome-140.0.3 google-chrome']})

    def test_preserve(self):
        path=self.root/'package.use/heritage'
        path.parent.mkdir()
        original='# keep\nx11-libs/fox:1.6 png # custom\n'
        path.write_text(original)
        for _ in range(2):i.commit_config(self.root,i.recommendations(MASK+USE,'amd64'),self.bak)
        self.assertEqual(path.read_text().count('png'),1)
        self.assertEqual(path.read_text().count('truetype'),1)
        self.assertEqual(len(list(self.bak.iterdir())),1)
        self.assertEqual(next(self.bak.glob('*/package.use')).read_text(),original)
        self.assertFalse((self.root/'make.conf').exists())

    def test_refuse_conflicts(self):
        path=self.root/'package.use'
        path.write_text('old data')
        with self.assertRaises(ValueError):i.commit_config(self.root,i.recommendations(USE,'amd64'),self.bak)
        self.assertEqual(path.read_text(),'old data')
        path.unlink()
        path.mkdir()
        (path/'heritage').write_text('x11-libs/fox:1.6 -png')
        with self.assertRaises(ValueError):i.additions(self.root,i.recommendations(USE,'amd64'))

    def test_staged_resolution(self):
        def fake(atoms,trial,advice=False,nodeps=False):
            root=trial/'etc/portage'
            if not (root/'package.accept_keywords/heritage').exists():return 1,MASK
            if not (root/'package.use/heritage').exists():return 1,USE
            return 0,''
        jobs=i.selection('core','none')
        with patch.object(i,'pretend',fake):
            delta,ready=i.propose(jobs,'amd64')
        self.assertEqual(ready,jobs)
        self.assertEqual(len(delta),2)
        self.assertFalse(list(self.root.iterdir()))

    def test_optional_license_layout(self):
        (self.root/'package.license').write_text('# unmanaged')
        jobs=i.selection('core','chrome')
        def fake(atoms,trial,advice=False,nodeps=False):
            return (1,LICENSE) if 'www-client/google-chrome' in atoms else (0,'')
        with patch.object(i,'pretend',fake):
            delta,ready=i.propose(jobs,'amd64')
        self.assertEqual(delta,{})
        self.assertEqual(list(ready),['core'])
        self.assertEqual((self.root/'package.license').read_text(),'# unmanaged')

    def test_only_approved(self):
        opts=SimpleNamespace(command='system',browser='chrome')
        jobs=i.selection('core','chrome')
        with patch.object(i,'inspect',return_value='amd64'),patch.object(i,'propose',return_value=(i.recommendations(MASK+LICENSE,'amd64'),jobs)),patch.object(i,'confirm',side_effect=[True,False]),patch.object(i,'resolve',return_value={'core':jobs['core']}),patch.object(i,'run',return_value=(0,'')):
            self.assertEqual(i.execute(jobs,opts),2)
        self.assertTrue((self.root/'package.accept_keywords/heritage').exists())
        self.assertFalse((self.root/'package.license').exists())

    def test_guardrails(self):
        jobs=i.selection('core','none')
        for package in ['chromium','steam','gimp','ark','chrome','lightdm','firefox']:
            self.assertNotIn(package,str(jobs))
        with patch.object(i,'run',return_value=(0,'')) as run:
            i.pretend(jobs['core'])
            args=run.call_args.args[0]
            for flag in ['--pretend','--autounmask=n','--autounmask-write=n','--exclude']:
                self.assertIn(flag,args)
            self.assertIn('sys-kernel/*',args[args.index('--exclude')+1])

    def test_optional_failures(self):
        jobs={'core':['essential'],'broken':['bad'],'ok':['good']}
        for code,expected,calls in [(0,2,3),(1,1,1)]:
            with patch.object(i,'inspect'),patch.object(i,'propose',return_value=({},jobs)),patch.object(i,'resolve',return_value=jobs),patch.object(i,'run',side_effect=[(code,''),(1,'failed'),(0,'')]) as run:
                self.assertEqual(i.execute(jobs,SimpleNamespace(command='system',browser='none')),expected)
                self.assertEqual(run.call_count,calls)

if __name__=='__main__':unittest.main()
