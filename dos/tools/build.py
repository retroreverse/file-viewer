"""Build CHRVIEW2.DLL (Cheersoft Fileviewer 2.0b, Worldgroup DOS) from src/.

    python3 -I tools/build.py       clean rebuild and comparison with ref/CHRVIEW2.DLL

Borland C++ 4.52 (BCC, TLINK 7.00) under headless DOSBox Staging.  The toolchain is mounted read-only.
Exit 0 only if every tool succeeded and the DLL is byte-identical.
"""
import hashlib
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC, OBJ, OUT = ROOT / 'src', ROOT / 'obj', ROOT / 'out'
DEDOS = Path(os.environ.get('RETRO_WORKSPACE', '.'))
WG200 = DEDOS / 'research/wg200-patches'
RUN286 = DEDOS / 'research/mbbs-62-td/toolchain/RUN286'
MOUNTS = {
    'b': WG200 / 'toolchain/BC45',      # Borland C++ 4.52
    'p': RUN286,                        # Phar Lap 286|DOS-Extender SDK
    's': WG200 / 'work/base200/src',    # Worldgroup 2.00 SDK headers
    'l': WG200 / 'toolchain/WG20DLIB',  # Worldgroup 2.00 SDK import libraries
}
TOOLS = {
    ('b', 'BIN/BCC.EXE'): 'd9ac724e30c19492ed71ee8edb99cbfc9ecfed934b8d13df0da4fbc89fc163a7',
    ('b', 'BIN/TLINK.EXE'): '9e6a56c81c8fd8b25dca93802f9cdb170c415b7379ba022beb666b47259eeddb',
    ('p', 'BC4/LIB/C0PHDLL.OBJ'): 'dcfbc031cab0ca55e1e23fb7725d46e6f80b897b213ed2c2578924d64b7d21b2',
    ('p', 'BC4/LIB/PHAPI.LIB'): '9a3858381611d55bbdcafa8e3fdb797a759badfca3e0e367dc41cfa618c0ff1c',
    ('l', 'GALIMP.LIB'): 'ca6ef38bf659f1ded02dc8be45d378a2cd426003a7dc60408b9d408dc16c0375',
    ('l', 'GSBLIMP.LIB'): 'dfaffac657aa31836d763fa40a0204298d56767037f955be2a6267eb1e705fe8',
}
REF = ROOT / 'ref/CHRVIEW2.DLL'
REFSHA = 'a43701854bda0951ef3039fc5fd63e596d6caa281ce6dd26c18d762570e514fa'
# the SDK's MAKDLL.CFG, without its output directory and warning switches
FLAGS = '-2 -P-c -d -mh! -h -Tt -DTSC_C -DPHARLAP -K -c -Ob -Oe -Os -k- -Ol -Op -g0'
CONF = ('[sdl]\noutput=surface\n[dosbox]\nmemsize=32\n[cpu]\ncore=normal\ncpu_cycles=max\n'
        '[mixer]\nnosound=true\n')


def crlf(path, lines):
    path.write_bytes(('\r\n'.join(lines) + '\r\n').encode('ascii'))


def check_inputs():
    """The toolchain is the expected one; src/ has no assembler and no data written as raw bytes."""
    for (drive, name), digest in TOOLS.items():
        assert hashlib.sha256((MOUNTS[drive] / name).read_bytes()).hexdigest() == digest, name
    for path in sorted(SRC.iterdir()):
        text = path.read_text('ascii')
        assert not re.search(r'\b(asm|__asm|_asm|__emit__)\b', text), f'{path.name}: assembler'
        assert not re.search(r'(\\x[0-9a-fA-F]{2}){3}', text), f'{path.name}: raw bytes in a string'
        assert not re.search(r'\b(0x[0-9a-fA-F]+[uUlL]*\s*,\s*){2}0x', text), \
            f'{path.name}: raw bytes in a table'


def message_numbers():
    """CHRVMSG.H: a message's number is its position in the .MSG file, not counting LANGUAGE."""
    text = (ROOT / 'ref/CHRVIEW2.MSG').read_bytes().decode('cp437')
    names, pos = [], 0
    while (start := text.find('{', pos)) >= 0:
        end = text.index('}', start)
        while text[end - 1] == '~':
            end = text.index('}', end + 1)
        name = re.search(r'([A-Z][A-Z0-9]*) $', text[pos:start])
        assert name, text[pos:start]
        if name[1] != 'LANGUAGE':
            names.append(name[1])
        pos = end + 1
    rows = ['/*', ' * CHRVMSG.H - Message and option numbers in vendor message-file order.', ' * Keep numeric values synchronized with the matching MSG file.', ' */', '']
    crlf(SRC / 'CHRVMSG.H', rows + [f'#define {name:<8} {n}' for n, name in enumerate(names)])


def dosbox(batch, timeout=300):
    """Run a batch file in obj/ (drive C:); no window, no sound."""
    home = OBJ / 'home'
    home.mkdir()
    (home / 'dosbox.conf').write_text(CONF)
    env = dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy')
    env.pop('DISPLAY', None)
    env.pop('WAYLAND_DISPLAY', None)
    for kind in ('CONFIG', 'STATE', 'CACHE', 'DATA'):
        env[f'XDG_{kind}_HOME'] = str(home / kind.lower())
        (home / kind.lower()).mkdir()
    command = ['timeout', str(timeout), 'dosbox-staging', '-conf', str(home / 'dosbox.conf'), '-noprimaryconf']
    for drive, path in MOUNTS.items():
        command += ['-c', f'mount {drive} "{path}" -ro']
    command += ['-c', f'mount c "{OBJ}"', '-c', 'c:', '-c', batch, '-c', 'exit']
    with (OBJ / 'DOSBOX.LOG').open('w') as log:
        return subprocess.run(command, env=env, stdin=subprocess.DEVNULL, stdout=log,
                              stderr=subprocess.STDOUT).returncode


def build(flags=FLAGS):
    for folder in (OBJ, OUT):
        shutil.rmtree(folder, ignore_errors=True)
        folder.mkdir()
    message_numbers()
    for name in ('CHRVIEW2.C', 'CHRVMSG.H'):
        crlf(OBJ / name, (SRC / name).read_text('ascii').splitlines())
    crlf(OBJ / 'BUILD.CFG', [flags, r'-IC:\;P:\INC;S:\;B:\INCLUDE'])
    crlf(OBJ / 'BUILD.LNK', [r'P:\BC4\LIB\C0PHDLL +', 'CHRVIEW2', 'CHRVIEW2', 'CHRVIEW2 /m',
                             r'P:\BC4\LIB\PHAPI L:\GALIMP L:\GSBLIMP /Twd /s /n', 'CHRVIEW2'])
    crlf(OBJ / 'TURBOC.CFG', [''])
    crlf(OBJ / 'TLINK.CFG', [''])
    crlf(OBJ / 'CHRVIEW2.DEF', ['PROTMODE'])
    crlf(OBJ / 'RUN.BAT', ['@echo off', r'set PATH=B:\BIN',
                           'BCC @BUILD.CFG CHRVIEW2.C > BCC.LOG', 'if errorlevel 1 goto end',
                           'TLINK @BUILD.LNK > TLINK.LOG', 'if errorlevel 1 goto end',
                           'echo ok > DONE', ':end'])
    code = dosbox('call RUN.BAT')
    for name in ('BCC.LOG', 'TLINK.LOG'):
        if (OBJ / name).exists():
            print('\n'.join(l for l in (OBJ / name).read_text('cp437').splitlines()
                            if re.match(r'(Error|Fatal|Warning|Undefined)', l)))
    if code or not (OBJ / 'DONE').exists():
        raise SystemExit(f'build failed (dosbox exit {code}); see {OBJ}')
    shutil.move(OBJ / 'CHRVIEW2.DLL', OUT / 'CHRVIEW2.DLL')


def compare():
    ours, ref = (OUT / 'CHRVIEW2.DLL').read_bytes(), REF.read_bytes()
    assert hashlib.sha256(ref).hexdigest() == REFSHA
    print(f'size {len(ours)}  sha256 {hashlib.sha256(ours).hexdigest()}')
    status = subprocess.run(['cmp', '-s', str(OUT / 'CHRVIEW2.DLL'), str(REF)]).returncode
    print(f'cmp -s exit {status}')
    return status


if __name__ == '__main__':
    check_inputs()
    build()
    sys.exit(compare())
