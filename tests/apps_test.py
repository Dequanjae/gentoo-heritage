import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'libexec'))
import apps

class UserApps(unittest.TestCase):
    def test_selection(self):
        with tempfile.TemporaryDirectory() as d:
            bundle=Path(d)/'Photon-Studio-test linux.flatpak'
            bundle.touch()
            with patch.object(apps.hermes,'install',return_value=True) as hermes, patch.dict(apps.os.environ,HERITAGE_PHOTON_BUNDLE=str(bundle)), patch.object(apps.os,'geteuid',return_value=1000), patch.object(apps.shutil,'which',return_value='flatpak'), patch.object(apps.subprocess,'run') as run:
                self.assertEqual(apps.main(['all']),0)
                hermes.assert_called_once()
                calls=[c.args[0] for c in run.call_args_list]
                self.assertTrue(all(c[0]=='flatpak' and '--user' in c for c in calls))
                self.assertEqual([c[-1] for c in calls if c[1]=='install'],['org.chromium.Chromium','com.valvesoftware.Steam',str(bundle),'io.github.Amethyst.ModManager//stable'])
                self.assertFalse(any('override' in c for c in calls))
                run.reset_mock()
                self.assertEqual(apps.main(['unknown']),64)
                run.assert_not_called()
                run.side_effect=[None,apps.subprocess.CalledProcessError(1,'flatpak'),None]
                self.assertEqual(apps.main(['steam','chromium']),2)
                self.assertEqual(run.call_args.args[0][-1],'org.chromium.Chromium')
    def test_root(self):
        with patch.object(apps.os,'geteuid',return_value=0):
            self.assertEqual(apps.main(['steam']),1)
if __name__=='__main__':unittest.main()
