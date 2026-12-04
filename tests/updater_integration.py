"""Local-only fixtures. Requires Python 3.12+, PowerShell 7 and built native test binaries.
No game/account data is read. The signing key generated here is disposable and separate.
"""
import argparse
import functools
import http.server
import json
import os
from pathlib import Path
import shutil
import subprocess
import threading
import time


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--workspace', required=True)
    ap.add_argument('--powershell', default='pwsh')
    args = ap.parse_args()
    project = Path(__file__).resolve().parents[1]
    root = Path(args.workspace).resolve()
    if root.exists():
        raise RuntimeError('Use a new empty test workspace.')
    root.mkdir(parents=True)
    server_root = root / 'http'
    server_root.mkdir()
    private, public = root / 'test-private.xml', root / 'test-public.blob'

    def ps(script, *params):
        subprocess.run([args.powershell, '-NoProfile', '-File', str(project/'tools'/script), *map(str, params)], check=True, capture_output=True, text=True)

    ps('New-UpdateKey.ps1', '-PrivateKeyPath', private, '-PublicKeyPath', public)

    class Quiet(http.server.SimpleHTTPRequestHandler):
        def do_GET(self):
            requests.append(self.path)
            super().do_GET()

        def log_message(self, *_):
            pass

    requests = []
    server = http.server.ThreadingHTTPServer(('127.0.0.1', 0), functools.partial(Quiet, directory=str(server_root)))
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    base = f'http://127.0.0.1:{server.server_port}'
    evidence = []

    def release(version, executable=None):
        d = server_root/version
        ps('New-UpdateRelease.ps1', '-Version', version, '-PrivateKeyPath', private, '-PublicKeyPath', public,
           '-Executable', executable or project/'bin/UpdaterFixture.exe', '-OutputDirectory', d,
           '-DownloadUrl', f'{base}/{version}/BatHoangManager.exe', '-AllowLoopbackTest')
        return d

    old, new, broken, hung = [release(v) for v in ['1.11.0', '1.11.1', '1.11.2', '1.11.3']]
    latest = server_root/'latest'
    latest.mkdir()
    source = root/'source'
    source.mkdir()
    shutil.copytree(old, source/'bundled')
    (source/'updater.ini').write_text(f'feed={base}/latest\n')
    cache, data = root/'cache', root/'data'

    def serve(d):
        for name in ['release.manifest', 'release.sig']:
            shutil.copy2(d/name, latest/name)

    def run(name, expected=None, *, source_dir=source, cache_dir=cache, data_dir=data, env=None, flags=(), ok=True):
        report = root/f'{len(evidence):02}-{name}.json'
        cmd = [str(project/'bin/UpdaterTests.exe'), 'run', str(source_dir), str(cache_dir), str(data_dir), str(public), str(report), *flags]
        p = subprocess.run(cmd, capture_output=True, text=True, timeout=25, env={**os.environ, **(env or {})})
        r = json.loads(report.read_text())
        assert (p.returncode == 0) == ok, (name, p.returncode, r)
        if expected:
            assert r.get('outcome') == expected, (name, r)
        evidence.append(dict(name=name, passed=True, **r))
        time.sleep(.2)  # The fake Manager exits 150ms after its readiness event.
        return r

    try:
        serve(new)
        def inspect(name, current='1.11.0', expected=None, ok=True, flags=()):
            report=root/f'{len(evidence):02}-{name}.json'
            before=len(requests)
            p=subprocess.run([str(project/'bin/UpdaterTests.exe'),'inspect',str(source),current,str(public),str(report),*flags],capture_output=True,text=True,timeout=20)
            result=json.loads(report.read_text())
            assert (p.returncode==0)==ok,(name,result)
            if expected:
                assert result.get('outcome')==expected,(name,result)
            assert not any(x.endswith('.exe') for x in requests[before:]),'Read-only check downloaded an executable'
            assert not cache.exists() and not data.exists(),'Read-only check modified installation/data'
            assert not (data/'fixture.txt').exists(),'Read-only check launched the Manager'
            evidence.append(dict(name=name,passed=True,**result))
            return result

        assert inspect('in-app-new-version',expected='available')['version']=='1.11.1'
        inspect('in-app-up-to-date',current='1.11.1',expected='up-to-date')
        inspect('in-app-development-ahead',current='1.11.2',expected='ahead')
        inspect('in-app-repeat-check',expected='available')
        inspect('in-app-cancelled',ok=False,flags=('--cancel',))
        (latest/'release.sig').write_bytes(bytes(384))
        assert 'signature' in inspect('in-app-signature-rejected',ok=False)['error'].lower()
        serve(new)
        with (latest/'release.manifest').open('ab') as f:
            f.write(b'evil=true\n')
        assert 'signature' in inspect('in-app-manifest-rejected',ok=False)['error'].lower()
        serve(new)
        (source/'updater.ini').write_text('feed=http://127.0.0.1:1/latest\n')
        inspect('in-app-offline-is-error',ok=False)
        (source/'updater.ini').write_text(f'feed={base}/latest\n')
        stage_cache=root/'stage-cache'
        def stage(name,current='1.11.0',expected=None,ok=True,flags=()):
            report=root/f'{len(evidence):02}-{name}.json'
            p=subprocess.run([str(project/'bin/UpdaterTests.exe'),'stage',str(source),str(stage_cache),current,str(public),str(report),*flags],capture_output=True,text=True,timeout=20)
            r=json.loads(report.read_text());assert (p.returncode==0)==ok,(name,r)
            if expected:assert r.get('outcome')==expected,(name,r)
            evidence.append(dict(name=name,passed=True,**r));return r
        stage('stage-up-to-date',current='1.11.1',expected='up-to-date')
        assert not stage_cache.exists()
        stage('stage-ahead',current='1.11.2',expected='ahead')
        stage_cache.mkdir();(stage_cache/'current.txt').write_text('1.10.0')
        stage('stage-download-verified',expected='staged')
        assert (stage_cache/'current.txt').read_text()=='1.10.0' and not data.exists()
        assert (stage_cache/'versions/1.11.1/BatHoangManager.exe').read_bytes()==(new/'BatHoangManager.exe').read_bytes()
        start=len(requests);stage('stage-repeat-no-payload-download',expected='staged')
        assert not any(x.endswith('.exe') for x in requests[start:])
        stage('stage-cancel-keeps-current',ok=False,flags=('--cancel',))
        serve(broken);(latest/'release.sig').write_bytes(bytes(384))
        stage('stage-bad-signature-keeps-current',ok=False)
        serve(broken);original_exe=(broken/'BatHoangManager.exe').read_bytes();(broken/'BatHoangManager.exe').write_bytes(original_exe[:-512])
        stage('stage-bad-payload-keeps-current',ok=False)
        assert not (stage_cache/'versions/1.11.2').exists() and not (stage_cache/'staging').exists()
        (broken/'BatHoangManager.exe').write_bytes(original_exe)
        (stage_cache/'blocked.txt').write_text('1.11.2');stage('stage-blocked-release-keeps-current',ok=False)
        assert (stage_cache/'current.txt').read_text()=='1.10.0' and not data.exists()
        serve(new)
        r = run('first-online-update', 'updated', flags=('--software-rendering','--eco-mode','3','--open-card','synthetic card'))
        assert r['version'] == '1.11.1'
        cli = (data/'fixture.txt').read_text()
        assert '--software-rendering' in cli and '--eco-mode' in cli and '"synthetic card"' in cli
        run('same-version-no-download', 'current')
        serve(old)
        r = run('older-server-no-downgrade', 'current')
        assert r['version'] == '1.11.1'
        serve(broken)
        r = run('startup-crash-rollback', 'fallback', env={'BHL_FIXTURE_CRASH_VERSION':'1.11.2'})
        assert r['version'] == '1.11.1' and (cache/'blocked.txt').read_text() == '1.11.2'
        r = run('failed-version-quarantined', 'fallback')
        assert r['version'] == '1.11.1'
        # Mutation must fail signature verification before installing an executable.
        serve(hung)
        with (latest/'release.manifest').open('ab') as f:
            f.write(b'evil=true\n')
        r = run('manifest-tamper-rejected', 'fallback')
        assert 'signature' in r['warning'].lower()
        serve(hung)
        sig = bytearray((latest/'release.sig').read_bytes()); sig[0] ^= 1
        (latest/'release.sig').write_bytes(sig)
        r = run('signature-tamper-rejected', 'fallback')
        assert 'signature' in r['warning'].lower()
        serve(hung)
        exe = hung/'BatHoangManager.exe'
        good = exe.read_bytes()
        exe.write_bytes(good[:-1] + bytes([good[-1] ^ 1]))
        r = run('payload-tamper-rejected', 'fallback')
        assert 'hash' in r['warning'].lower()
        exe.write_bytes(good[:-512])
        r = run('truncated-download-rejected', 'fallback')
        assert 'hash' in r['warning'].lower()
        assert not (cache/'versions/1.11.3').exists() and not (cache/'staging').exists()
        exe.write_bytes(good)
        r = run('hung-startup-no-overlap', env={'BHL_FIXTURE_HANG_VERSION':'1.11.3'}, ok=False)
        assert 'acknowledge' in r['error'] and (cache/'current.txt').read_text() == '1.11.1'
        time.sleep(2.2)  # Finish only the fixture we started, without killing any processes.
        run('retry-after-hang', 'updated')
        # Keep an active Manager lock; opening the launcher must leave it untouched.
        import ctypes
        kernel = ctypes.WinDLL('kernel32', use_last_error=True)
        kernel.CreateFileW.restype = ctypes.c_void_p
        handle = kernel.CreateFileW(str(data/'manager.lock'), 0xC0000000, 0, None, 4, 0x80, None)
        assert handle not in (None, ctypes.c_void_p(-1).value)
        try:
            run('active-manager-preserved', 'already-running')
        finally:
            kernel.CloseHandle(ctypes.c_void_p(handle))
        # A non-PE file is never launched even if its manifest is correctly signed.
        invalid = root/'not-an-exe.bin'; invalid.write_bytes(b'x'*4096)
        not_pe = release('1.11.4', invalid); serve(not_pe)
        r = run('signed-non-pe-rejected', 'fallback')
        assert 'executable' in r['warning'].lower()
        # Missing payload behaves like an incomplete publication and preserves current.
        serve(not_pe); (not_pe/'BatHoangManager.exe').unlink()
        r = run('missing-payload-rejected', 'fallback')
        assert '404' in r['warning']
        # Offline paths use the signed bundled/cache files, never an unchecked EXE.
        (source/'updater.ini').write_text('feed=http://127.0.0.1:1/latest\n')
        run('offline-cached-launch', 'fallback')
        r = run('offline-first-install', 'fallback', cache_dir=root/'offline-cache', data_dir=root/'offline-data')
        assert r['version'] == '1.11.0'
        empty = root/'empty-source'; empty.mkdir(); shutil.copy2(source/'updater.ini', empty/'updater.ini')
        run('offline-without-bundle-clear-error', source_dir=empty, cache_dir=root/'empty-cache', data_dir=root/'empty-data', ok=False)
        cache_exe = cache/'versions/1.11.3/BatHoangManager.exe'
        cache_exe.write_bytes(b'corrupt')
        r = run('corrupt-cache-recovers-from-signed-bundle', 'fallback')
        assert r['version'] == '1.11.0'
        result = dict(passed=True, scope='Local synthetic EXEs only; no game login or real accounts.', checks=len(evidence), results=evidence)
        (root/'result.json').write_text(json.dumps(result, indent=2))
        print(json.dumps(dict(passed=True, checks=len(evidence), report=str(root/'result.json'))))
    finally:
        server.shutdown(); server.server_close()


if __name__ == '__main__':
    main()
