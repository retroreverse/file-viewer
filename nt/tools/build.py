"""Build DANTXT.DLL (Worldgroup Text File Viewer 1.00 for Windows NT) from src/.

    python3 -I tools/build.py            clean rebuild and comparison with ref/DANTXT.DLL
    python3 -I tools/build.py link       link the objects of the last build again

Borland C++ 5.0 (BCC32, TLINK32, IMPLIB) under Wine, in a private prefix of this folder.
TLINK32 runs under libfaketime, for the date it writes in the PE header.
"""
import datetime
import hashlib
import os
import re
import shutil
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC, OBJ, OUT = ROOT / 'src', ROOT / 'obj', ROOT / 'out'
PREFIX = ROOT / 'wineprefix'
DEDOS = Path(os.environ.get('RETRO_WORKSPACE', '.'))
BC = DEDOS / 'research/nt-gsbl/toolchain/BC50'
CC = BC / 'BIN/bcc32.exe'
RTLINC = DEDOS / 'research/nt-gsbl/toolchain/BC5/INCLUDE'
HEADERS = DEDOS / 'reconstructions/lord-nt-decomp/vendor/inc'
SDK = DEDOS / 'research/elwynor-rebuilds/ezeglobs/build/nt-sdk'
FAKETIME = DEDOS / 'research/elwynor-rebuilds/ezedmpst/classic/EZEDMPST/libfaketime.so.1'
TOOLS = {   # Borland C++ 5.0, files of February 1996
    'BIN/bcc32.exe': '30740914bef525244166b5920cb404f27b3f7ef875c091f1088d8b47ac491ee5',
    'BIN/tlink32.exe': '811f05efdf6e7c3b3a18f3783f1690dca56c6351b698491bac809fbbb354c616',
    'LIB/c0d32.obj': 'b9055fd26dfc135921efe41bd940021929911dfec914f203a7abb08722dc9088',
    'LIB/cw32mti.lib': 'f34b5be14c04cc865d92d8964e84998d339209fb07d242deabab9b31c849a90e',
    'LIB/import32.lib': 'fbea7a2ac0f8ed1542b6d328ee43877d1e3d9b36b426672fff65d9adb2ac1cbe',
}
REF = ROOT / 'ref/DANTXT.DLL'
REFSHA = '1a106208335642745e1bc68e97fedc2b890b515c85aa1bf640cc7c5cca1a3cba'
LINKED = datetime.datetime(1996, 11, 15, 15, 42, 22)     # the time in the PE header of the reference

FLAGS = '-c -w- -3 -a4 -WM -D_RTLDLL -d -K -k- -DGCWINNT'.split()
MODULES = ['DANTXT']


def win(path):
    return 'Z:' + str(path).replace('/', '\\')


def environment(**more):
    env = dict(os.environ, DISPLAY='', WINEDEBUG='-all', WINEPREFIX=str(PREFIX),
               WINEDLLOVERRIDES='winemenubuilder.exe=d', TZ='UTC')
    env.update(more)
    return env


def run(command, log, env=None):
    with log.open('wb') as out:     # a file: Wine's services would keep a pipe open for good
        done = subprocess.run([str(c) for c in command], cwd=ROOT, env=env or environment(),
                              stdin=subprocess.DEVNULL, stdout=out, stderr=subprocess.STDOUT, timeout=300)
    text = log.read_bytes().decode('latin1')
    if done.returncode or re.search(r'^\s*(Error|Fatal)', text, re.M):
        raise SystemExit(f'{log.name}: exit {done.returncode}\n{text[-3000:]}')
    return text


def server(env, option):
    """wineserver of WINEPREFIX, which is this folder's: -p keeps it running, -k ends it."""
    assert env['WINEPREFIX'] == str(PREFIX)
    if option == '-k':
        subprocess.run(['wineserver', '-k'], env=env, stderr=subprocess.DEVNULL)
        subprocess.run(['wineserver', '-w'], env=env, stderr=subprocess.DEVNULL, timeout=60)
        return
    subprocess.Popen(['wineserver', option], env=env, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                     stderr=subprocess.DEVNULL, start_new_session=True)
    time.sleep(1)


def check_inputs():
    """The toolchain is the expected one; src/ has no assembler and no data written as raw bytes."""
    for name, digest in TOOLS.items():
        assert hashlib.sha256((BC / name).read_bytes()).hexdigest() == digest, name
    for path in sorted(SRC.iterdir()):
        text = path.read_text('latin1')
        assert not re.search(r'\b(asm|__asm|_asm|__emit__)\b', text), f'{path.name}: assembler'
        assert not re.search(r'(\\x[0-9a-fA-F]{2}){3}', text), f'{path.name}: raw bytes in a string'
        assert not re.search(r'\b(0x[0-9a-fA-F]+[uUlL]*\s*,\s*){2}0x', text), \
            f'{path.name}: raw bytes in a table'


def compile_units():
    include = ['-I' + win(p) for p in (SRC, HEADERS, RTLINC)]
    for name in MODULES:
        run(['wine', CC, *FLAGS, *include,
             '-o' + win(OBJ / f'{name}.OBJ'), win(SRC / f'{name}.C')], OBJ / f'{name}.LOG')


def message_numbers():
    """src/DANTXTM.H: an option's number is its position in the .MSG file, not counting LANGUAGE."""
    text = (ROOT / 'ref/DANTXT.MSG').read_bytes().decode('latin1')
    names = [n for n in re.findall(r'(?m)^([A-Z][A-Z0-9]*) \{', text) if n != 'LANGUAGE']
    rows = ['/*', ' * DANTXTM.H - Message and option numbers in vendor message-file order.', ' * Keep numeric values synchronized with the matching MSG file.', ' */', '']
    rows += [f'#define {name:<8} {number}' for number, name in enumerate(names)]
    (SRC / 'DANTXTM.H').write_bytes('\r\n'.join(rows + ['']).encode())


def link():
    for path in OUT.glob('*.*'):
        path.unlink()
    objects = [BC / 'LIB/c0d32.obj'] + [OBJ / f'{n}.OBJ' for n in MODULES]
    # The order of the libraries decides the order of the imports.
    libraries = [BC / 'LIB/cw32mti.lib', BC / 'LIB/import32.lib', SDK / 'wgserver.lib', SDK / 'galgsbl.lib']
    dll = OUT / 'dantxt.DLL'          # the name TLINK32 writes in the export table
    response = OUT / 'LINK.RSP'
    response.write_text(' '.join(['-Tpd -ap -c -m -V3.10', *map(win, objects)])
                        + f",{win(dll)},{win(OUT / 'DANTXT.MAP')}," + ' '.join(map(win, libraries)) + '\n')
    server(environment(), '-k')
    fake = environment(LD_PRELOAD=str(FAKETIME), FAKETIME=LINKED.strftime('%Y-%m-%d %H:%M:%S'),
                       FAKETIME_DONT_FAKE_MONOTONIC='1')
    server(fake, '-p')
    try:
        run(['wine', BC / 'BIN/tlink32.exe', '@' + win(response)], OUT / 'LINK.LOG', fake)
    finally:
        server(fake, '-k')
    dll.rename(OUT / 'DANTXT.DLL')


def compare():
    ours, ref = (OUT / 'DANTXT.DLL').read_bytes(), REF.read_bytes()
    assert hashlib.sha256(ref).hexdigest() == REFSHA
    print(f'size {len(ours)}  sha256 {hashlib.sha256(ours).hexdigest()}')
    status = subprocess.run(['cmp', '-s', str(OUT / 'DANTXT.DLL'), str(REF)]).returncode
    print(f'cmp -s exit {status}')
    return status


def main():
    check_inputs()
    if sys.argv[1:2] != ['link']:
        server(environment(), '-k')
        for folder in (OBJ, OUT, PREFIX):
            shutil.rmtree(folder, ignore_errors=True)
            folder.mkdir()
        run(['wineboot', '-u'], OUT / 'WINEBOOT.LOG')
        server(environment(), '-p')
        message_numbers()
        compile_units()
    link()
    return compare()


if __name__ == '__main__':
    sys.exit(main())
