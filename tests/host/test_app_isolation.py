"""Isolated apps on Linux: real supervisor, real cicfw-app, real LVGL, fake graphics.
Elsewhere it runs itself in Docker: docker build -t cfw-app-test tests/app
"""
from concurrent.futures import ThreadPoolExecutor
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(Path(__file__).parent))
from test_diagd import Car  # noqa: E402  fake MOIP service
LVGL = ROOT / 'out/deps/lvgl'
SDK = ROOT / 'out/sdk'


BUILT = (LVGL / 'src').is_dir() and (SDK / 'include/cicfw/app.h').is_file()


@unittest.skipUnless(sys.platform == 'linux' and shutil.which('gcc') and BUILT, 'requires Linux GCC and a built SDK')
class IsolationTests(unittest.TestCase):
    def test_lifecycle(self):
        with tempfile.TemporaryDirectory() as folder:
            t = Path(folder)
            app = t / 'app'
            app.mkdir()
            flags = ['gcc', '-g', '-O1', '-std=gnu99', '-DLV_CONF_INCLUDE_SIMPLE', '-I' + str(SDK / 'include'),
                     '-I' + str(ROOT / 'include'), '-I' + str(ROOT / 'src'), '-I' + str(LVGL)]
            strict = ['-Wall', '-Wextra', '-Werror']
            paths = ['-DCF_LOG_ROOT="%s/logs"' % t, '-DCF_LOG_MAX=4000L', '-DCF_APP_PERF_MS=300u', '-DCF_APP_DATA_ROOT="%s/data"' % t, '-DCF_APP_GFX_LIBRARY="%s/gfx.so"' % t]
            # LVGL takes most of the time and does not change: keep the archive.
            contract = (SDK / 'include/cicfw/lvgl_config.h').read_bytes()
            archive = ROOT / 'out/host' / ('lvgl-linux-%s.a' % hashlib.sha256(contract + repr(flags).encode()).hexdigest()[:12])
            jobs = []
            if not archive.is_file():
                jobs = [[*flags, '-w', '-c', s, '-o', t / ('lv%d.o' % i)]
                        for i, s in enumerate(sorted((LVGL / 'src').rglob('*.c')))]
            jobs.append([*flags, *strict, *paths, '-c', ROOT / 'src/app/host.c', '-o', t / 'host.o'])
            jobs += [[*flags, '-c', ROOT / s, '-o', t / (Path(s).stem + '.o')] for s in
                     ('src/app/manager.c', 'src/app/font16.c','src/app/letters.c', 'src/app/icons.c', 'src/runtime/lang.c', 'src/ui/ui.c', 'src/diag/client.c', 'src/diag/moip.c', 'src/lvgl/contract.c')]
            jobs.append([*flags, *strict, '-fPIC', '-shared', ROOT / 'tests/app/fake_gfx.c', '-o', t / 'gfx.so'])
            jobs.append([*flags, *strict, '-fPIC', '-shared', ROOT / 'examples/app-demo/app.c', '-o', app / 'app.so'])
            jobs.append([*flags, *strict, '-DCF_APP_HANG_MS=2500u', '-DCF_APP_RETRY_MS=300u', ROOT / 'tests/app/harness.c',
                         ROOT / 'src/app/supervisor.c', ROOT / 'src/runtime/lang.c', '-pthread', '-o', t / 'harness'])
            jobs.append([*flags, *strict, ROOT / 'tests/app/slowpaint.c', ROOT / 'src/app/supervisor.c', ROOT / 'src/runtime/lang.c',
                         '-pthread', '-o', t / 'slowpaint'])  # with the times of the car
            with ThreadPoolExecutor(4) as pool:
                for r in pool.map(lambda c: subprocess.run([str(x) for x in c], capture_output=True, text=True), jobs):
                    self.assertEqual(r.returncode, 0, r.stderr)
            if not archive.is_file():
                subprocess.run(['ar', 'rcs', str(t / 'lvgl.a'), *map(str, t.glob('lv*.o'))], check=True)
                archive.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(t / 'lvgl.a', archive)
            own = [str(o) for o in t.glob('*.o') if not o.name.startswith('lv')]
            subprocess.run(['gcc', '-rdynamic', '-Wl,--no-as-needed', *own, '-Wl,--whole-archive', str(archive), '-Wl,--no-whole-archive', '-lm', '-ldl', '-pthread',
                            '-o', str(t / 'cicfw-app')], check=True)
            ini = (ROOT / 'examples/app-demo/plugin.ini').read_text(encoding='utf-8')
            (app / 'plugin.ini').write_text(ini + '\ndata=shared-folder\n', encoding='utf-8', newline='\n')
            # A picture that takes 10 s while the CIC starts is not a hang; one that holds the screen back is.
            for how, wait in ([], '10000'), (['hide'], '30000'):
                slow = t / ('slow%d.log' % len(how))
                r = subprocess.run([str(t / 'slowpaint'), str(t / 'cicfw-app'), str(app), *how], timeout=60,
                                   env=dict(os.environ, CFW_FAKE_GFX_LOG=str(slow), CFW_FAKE_GFX_SLOW_MS=wait))
                self.assertEqual(r.returncode, 0)
                self.assertIn('slow-begin', slow.read_text())
            shutil.rmtree(t / 'data', ignore_errors=True)
            log = t / 'gfx.log'
            subprocess.run([*flags, '-w', str(ROOT / 'src/diag/diagd.c'), str(ROOT / 'src/diag/moip.c'), '-o', str(t / 'cfwdiagd')],
                           check=True)
            car = Car()
            service = subprocess.Popen([str(t / 'cfwdiagd'), '-p', str(car.port), '-l', '10210'])
            try:
                r = subprocess.run([str(t / 'harness'), str(t / 'cicfw-app'), str(app), str(t / 'logs')],
                                   env=dict(os.environ, CFW_FAKE_GFX_LOG=str(log)), timeout=110)
            finally:
                service.kill()
                service.wait()
            self.assertTrue(car.sessions, 'the request reached the car')
            self.assertEqual(r.returncode, 0)
            self.assertEqual([p.name for p in (t / 'data').iterdir()], ['shared-folder'], 'data= names the data folder')
            events = [line.split()[0] for line in log.read_text().splitlines()]
            self.assertEqual(events.count('restore'), 1, 'only the process killed on screen needs a restore')
            self.assertEqual(events.count('open'), events.count('close') + 1)
            self.assertNotIn('BAD', events)
            told = ''.join(p.read_text(errors='replace') for p in (t / 'logs').rglob('plugin.log*'))
            self.assertRegex(told, r'cpu: app \d+\.\d% \(its job \d+\.\d%\); \d+ turns, \d+ ms each, longest \d+ ms; ram: app [1-9]\d* KB')


if __name__ == '__main__':
    docker = shutil.which('docker')
    if sys.platform != 'linux' and BUILT and docker and \
            subprocess.run([docker, 'image', 'inspect', 'cfw-app-test'], capture_output=True).returncode == 0:
        sys.exit(subprocess.call([docker, 'run', '--rm', '--init', '--network', 'none', '-v', '%s:/repo' % ROOT, '-w', '/repo',
                                  'cfw-app-test', 'python3', '-u', 'tests/host/test_app_isolation.py']))
    unittest.main()
