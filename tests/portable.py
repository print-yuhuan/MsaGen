"""Verify the Windows distribution using only the Python standard library."""
import ctypes
import hashlib
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile
from zipfile import ZipFile


ROOT = Path(__file__).resolve().parents[1]


def check(condition, error):
    if not condition:
        raise RuntimeError(error)


def check_program(path, version):
    data = path.read_bytes()
    offset, = struct.unpack_from('<I', data, 0x3c)
    check(data[offset:offset+6] == b'PE\0\0\x64\x86', f'{path.name}: expected x64')
    if path.name == 'MsaGen.exe':
        check(b'PerMonitorV2' in data, 'Missing desktop DPI manifest')
    api = ctypes.WinDLL('version')
    size = api.GetFileVersionInfoSizeW(str(path), None)
    check(size > 0, f'{path.name}: missing version resource')
    info = ctypes.create_string_buffer(size)
    check(api.GetFileVersionInfoW(str(path), 0, size, info), f'{path.name}: unreadable version')
    for field, value in [('FileVersion', version), ('ProductVersion', version),
                         ('ProductName', 'MsaGen'), ('CompanyName', '欤歡')]:
        key = '\\StringFileInfo\\080404B0\\' + field
        text, length = ctypes.c_wchar_p(), ctypes.c_uint()
        ok = api.VerQueryValueW(info, key, ctypes.byref(text), ctypes.byref(length))
        check(ok and text.value == value, f'{path.name}: {field} = {text.value!r}')


def check_zip(archive, dest):
    digest = hashlib.sha256(archive.read_bytes()).hexdigest()
    manifest = archive.with_name('SHA256SUMS.txt').read_text('ascii').strip()
    check(manifest == f'{digest}  {archive.name}', 'ZIP checksum mismatch')
    files = {name: ROOT/name for name in ('README.md', 'NOTICE', 'LICENSE', 'THIRD_PARTY_NOTICES.md')}
    for pattern in ('docs/*.md', 'docs/images/*.png', 'licenses/*.txt'):
        for path in ROOT.glob(pattern):
            files[path.relative_to(ROOT).as_posix()] = path
    files['licenses/MsaGen-LICENSE.txt'] = ROOT/'LICENSE'
    names = {'MsaGen/' + name for name in [*files, 'MsaGen.exe', 'MsaGen-cli.exe']}
    with ZipFile(archive) as package:
        check(sorted(package.namelist()) == sorted(names), 'Unexpected, duplicate or missing ZIP entries')
        check(package.testzip() is None, 'Corrupt ZIP entry')
        for name, path in files.items():
            check(package.read('MsaGen/' + name) == path.read_bytes(), 'File mismatch: ' + name)
        package.extractall(dest)
    print(f'{len(names)} files verified. SHA-256 {digest}', flush=True)


def main(archive):
    check(os.name == 'nt', 'This check requires Windows')
    tag = (ROOT/'README.md').read_text('utf8').splitlines()[0].split()[-1]
    check(re.fullmatch(r'v\d+\.\d+', tag) and archive.name == f'MsaGen-{tag}-Windows-x64.zip',
          'Archive name must match the documented version')
    with tempfile.TemporaryDirectory(prefix='MsaGen 解压 验证 ') as tmp:
        folder = Path(tmp)
        check_zip(archive, folder)
        app = folder/'MsaGen'
        for name in ('MsaGen.exe', 'MsaGen-cli.exe'):
            check_program(app/name, tag)
        win = Path(os.environ['SystemRoot'])
        env = dict(os.environ, PATH=os.pathsep.join(map(str, [win/'System32', win])),
                   TEMP=tmp, TMP=tmp, PYTHONUTF8='1')
        banner = subprocess.check_output([app/'MsaGen-cli.exe', '--version'], cwd=folder,
                                         env=env, timeout=15).decode('utf8').strip()
        check(banner == 'MsaGen CLI ' + tag, banner)
        moved = app.rename(folder/'移动后 MsaGen')
        subprocess.run([sys.executable, '-X', 'utf8', ROOT/'tests/cli.py', moved/'MsaGen-cli.exe', '-v'],
                       cwd=folder, env=env, check=True, timeout=240)
        print(f'{tag} portable checks passed')


if __name__ == '__main__':
    if len(sys.argv) != 2:
        sys.exit('Usage: python tests/portable.py PATH_TO_ZIP')
    main(Path(sys.argv[1]).resolve())
