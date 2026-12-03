"""ST-03: exact payload and source-derived core manifest unit tests."""
import hashlib
import importlib.util
import json
import tempfile
import unittest
from pathlib import Path

REPO=Path(__file__).resolve().parents[1]
SPEC=importlib.util.spec_from_file_location(
    'manifest_generator',REPO/'scripts'/'generate_core_manifest_v1.py')
module=importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(module)


class CoreManifestTests(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root=Path(self.temp.name)/'release'
        self.cores=self.root/'cubegm'/'cores'
        self.cores.mkdir(parents=True)
        (self.cores/'fceumm_libretro.so').write_bytes(b'FCEUMM verified synthetic')
        (self.cores/'quicknes_libretro.so').write_bytes(b'QUICKNES synthetic')
        (self.cores/'frogui_libretro.so').write_bytes(b'FRONTEND not selectable')
        self.source=REPO/'frogui_libretro.c'

    def create(self):
        return module.create(self.root,self.source,'a'*40,'test-snapshot')

    def test_real_source_mapping_and_installed_binary_hashes(self):
        manifest=self.create()
        self.assertEqual(manifest['schema_version'],1)
        self.assertEqual(manifest['launcher'],'treefrogui-enhanced')
        self.assertEqual(manifest['source_revision'],'a'*40)
        self.assertFalse(manifest['ra_capabilities'])
        installed={r['basename']:r for r in manifest['cores']}
        self.assertEqual(set(installed),{'fceumm_libretro.so','quicknes_libretro.so'})
        self.assertEqual(installed['fceumm_libretro.so']['sha256'],
                         hashlib.sha256(b'FCEUMM verified synthetic').hexdigest())
        mapping={row['physical_folder']:row
                 for row in manifest['folder_defaults']}
        self.assertEqual(mapping['FC']['default_core'],
                         'cubegm/cores/fceumm_libretro.so')
        self.assertEqual(mapping['nes']['default_core'],
                         'cubegm/cores/quicknes_libretro.so')
        self.assertFalse(mapping['nest']['available'])
        self.assertEqual(mapping['FC']['priority'],
                         ['cubegm/cores/fceumm_libretro.so'])
        self.assertEqual(mapping['psp']['default_core'],
                         'cubegm/cores/ppsspp_libretro.so')
        self.assertFalse(next(x for x in manifest['conditional_standalones']
                              if 'psp' in x['physical_folders'])['available'])
        manifest_path=self.root/module.OUTPUT
        self.assertTrue(manifest_path.is_file())
        self.assertEqual(json.loads(manifest_path.read_text()),manifest)
        first=manifest_path.read_bytes()
        self.create()
        self.assertEqual(first,manifest_path.read_bytes())

    def test_standalone_precedence_is_explicit_but_not_ra_certification(self):
        (self.root/'cubegm'/'pcsx4all').write_bytes(b'synthetic executable')
        manifest=self.create()
        ps1=next(x for x in manifest['conditional_standalones']
                 if 'ps1' in x['physical_folders'])
        self.assertTrue(ps1['available'])
        self.assertIn('standalone',ps1['priority'])
        self.assertEqual(manifest['ra_capabilities'],[])

    def test_no_binary_or_invalid_source_revision_fails_closed(self):
        with self.assertRaises(ValueError):
            module.create(self.root,self.source,'short','test')
        with self.assertRaises(ValueError):
            module.create(self.root,self.source,'a'*40,'bad id with spaces')
        with self.assertRaises(ValueError):
            module.create(self.root,self.root/'nonexistent.c','a'*40,'test')

    def test_untrusted_symlinked_core_fails(self):
        link=self.cores/'fake_libretro.so'
        try:
            link.symlink_to(self.cores/'fceumm_libretro.so')
        except (OSError,NotImplementedError):
            self.skipTest('Symlinks unavailable on host')
        with self.assertRaisesRegex(ValueError,'Unsafe packaged core'):
            self.create()


if __name__=='__main__':
    unittest.main()
