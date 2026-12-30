#!/usr/bin/env python3
"""Audit source contracts and verify the complete, unmodified linker output.

Run with --rebuild for a clean build followed by all checks, or --self-test
for synthetic regression tests of the audit itself. Never print C bodies.
The checked-in evidence records compiler offsetof results and MAP addresses.
"""
import argparse
import hashlib
import io
import json
from pathlib import Path
import re
import subprocess
import sys
import zipfile
sys.path.insert(0, str(Path(__file__).resolve().parent))
from polishlib import c_tokens, documented_address, functions, masked, source_issues

ROOT = Path(__file__).resolve().parents[1]

def require(condition, reason):
    if not condition:
        raise ValueError(reason)

def digest(data):
    return hashlib.sha256(data).hexdigest()

def map_symbols(text):
    return {m[3].lstrip('_').lower(): (int(m[1], 16), int(m[2], 16))
            for m in re.finditer(r'^\s*([0-9A-F]{4}):([0-9A-F]{4,8})\s+(?:Idle\s+)?(_\w+)\s*$', text, re.M | re.I)}

def reference(info):
    if 'reference' in info:
        return (ROOT / info['reference']).read_bytes()
    with zipfile.ZipFile(info['archive']) as archive:
        member = archive.read(info['member'])
    if 'nested_member' in info:
        with zipfile.ZipFile(io.BytesIO(member)) as nested:
            return nested.read(info['nested_member'])
    return member

def verify_source(info):
    source_path = ROOT / info['source']
    authored = sorted(p for p in source_path.parent.rglob('*') if p.suffix.upper() in {'.C', '.H'})
    require({str(p.relative_to(ROOT)) for p in authored} == set(info['banner_files']), 'authored source inventory changed')
    all_functions = []
    struct_count = 0
    offsets = 0
    for path in authored:
        source = path.read_text()
        require(source.startswith('/*\n * ' + path.name + ' - '), path.name + ': missing file banner')
        issues = source_issues(source)
        require(not issues, path.name + ': ' + ', '.join(issues))
        definitions = functions(source)
        for definition in definitions:
            name = definition['name']
            require(name in info['addresses'], 'unrecorded function definition')
            segment, offset = info['addresses'][name]
            address = f'{segment:04X}:{offset:04X}' if info['format'] == 'NE' else f'0x{info["code_base"] + offset:08X}'
            require(documented_address(source, definition) == address, 'missing or incorrect function address contract')
        all_functions.extend(f['name'] for f in definitions)
        for match in re.finditer(r'\bstruct\s*(\w+\s*)?\{([^{}]*)\}\s*(\w*)\s*;', masked(source)):
            require(struct_count < len(info['layouts']), 'unrecorded struct definition')
            layout = info['layouts'][struct_count]
            struct_count += 1
            tag, variable = (match[1] or '').strip(), match[3]
            require((tag or 'polish_' + variable) == layout['tag'], 'struct inventory changed')
            body = source[match.start(2):match.end(2)]
            fields = list(re.finditer(r'(?m)^\s*[^;\n]+;[^\n]*', body))
            require(len(fields) == len(layout['fields']), 'struct field inventory changed')
            for field, expected in layout['fields'].items():
                candidates = [f[0] for f in fields if re.search(r'\b' + field + r'\s*(?:\[[^]]*\])?\s*;', f[0])]
                require(len(candidates) == 1, 'missing struct field')
                annotation = re.search(r'/\*\s*\+0x([0-9A-F]+)\b', candidates[0])
                require(annotation is not None and int(annotation[1], 16) == expected, 'incorrect or missing struct offset')
                offsets += 1
    require(len(all_functions) == len(set(all_functions)) == info['function_count'], 'function inventory changed')
    require(set(all_functions) == set(info['addresses']), 'function coverage is incomplete')
    require(offsets == info['field_count'] and struct_count == len(info['layouts']), 'struct coverage is incomplete')
    token_bytes = '\n'.join(c_tokens(source_path.read_text())).encode()
    require(digest(token_bytes) == info['polished_token_sha256'], 'source tokens changed: rebuild and renew evidence deliberately')
    # Headers contain program-visible message constants, even though they have no functions.
    for filename, expected in info['header_token_sha256'].items():
        require(digest('\n'.join(c_tokens((ROOT / filename).read_text())).encode()) == expected, 'message-number tokens changed')
    return len(all_functions), offsets

def verify_maps(info):
    current = map_symbols((ROOT / info['map']).read_text())
    witness_path = ROOT / 'tools/address-witness.MAP'
    witness = {}
    if 'witness_sha256' in info:
        require(digest(witness_path.read_bytes()) == info['witness_sha256'], 'private-symbol witness map changed')
        witness = map_symbols(witness_path.read_text())
    for name, address in info['addresses'].items():
        original = info['original_names'][name].lower()
        observed = current.get(name.lower(), witness.get(original))
        require(observed == tuple(address), 'MAP function address changed')

def verify_binary(info):
    path = ROOT / info['binary']
    ours, expected = path.read_bytes(), reference(info)
    require(digest(expected) == info['sha256'], 'reference SHA-256 changed')
    require(digest(ours) == info['sha256'], 'built DLL SHA-256 differs')
    status = subprocess.run(['cmp', '-s', str(path), '-'], input=expected).returncode
    require(status == 0, 'literal cmp -s failed')
    return status

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--rebuild', action='store_true')
    parser.add_argument('--self-test', action='store_true')
    args = parser.parse_args()
    if args.self_test:
        return subprocess.run([sys.executable, '-I', str(ROOT / 'tools/test_audit.py')]).returncode
    info = json.loads((ROOT / 'tools/polish-evidence.json').read_text())
    verify_source(info)
    if args.rebuild:
        subprocess.run(info['build_command'], cwd=ROOT, check=True)
    functions_count, fields = verify_source(info)
    verify_maps(info)
    status = verify_binary(info)
    report = dict(functions=functions_count, documented=functions_count, struct_fields=fields,
                  placeholders=0, gotos=len(re.findall(r'\bgoto\b', masked((ROOT / info['source']).read_text()))), unannotated_gotos=0, unauthorized_assembly=0, raw_hex_runs=0,
                  cmp_exit=status, sha256=info['sha256'])
    (ROOT / 'tools/audit-results.json').write_text(json.dumps(report, indent=2) + '\n')
    print(f'{ROOT.name}: placeholders 0; functions {functions_count}/{functions_count}; fields {fields}/{fields}; guardrails PASS; cmp -s exit {status}')
    print(f'SHA-256 {info["sha256"]}')
    return 0

if __name__ == '__main__':
    try:
        sys.exit(main())
    except (ValueError, OSError, subprocess.CalledProcessError) as error:
        sys.exit('audit failed: ' + str(error))
