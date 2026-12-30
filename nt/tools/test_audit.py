#!/usr/bin/env python3
"""Synthetic checks for the audit's lexer, definition coverage and contracts."""
from pathlib import Path
import sys
import unittest
import tempfile
import hashlib
from unittest.mock import patch
sys.path.insert(0, str(Path(__file__).resolve().parent))
import audit
from polishlib import c_tokens, documented_address, functions, masked, source_issues

class AuditTests(unittest.TestCase):
    def test_split_signatures(self):
        source = 'char * EXPORT /* return type */\nname( /* args */\nint n)\n{ return "}"; }\n'
        found = functions(source)
        self.assertEqual([f['name'] for f in found], ['name'])
        self.assertEqual(found[0]['start'], 0)

    def test_initializers_are_not_functions(self):
        self.assertEqual(functions('struct s x={0}; int a[]={1,2};'), [])

    def test_every_function_must_have_its_own_comment(self):
        source = '/* Work.\n * Original address: 0002:0000.\n */\nvoid one(void) {}\nvoid two(void) {}'
        one, two = functions(source)
        self.assertEqual(documented_address(source, one), '0002:0000')
        self.assertIsNone(documented_address(source, two))

    def test_address_must_end_comment(self):
        source = '/* Original address: 0x00401000. More prose. */\nvoid one(void) {}'
        self.assertIsNone(documented_address(source, functions(source)[0]))

    def test_placeholders_are_identifier_tokens(self):
        for word in ['sub_1','g_data','d_data','loc_here','lab_here','arg','arg2','var3','tmp9','unk_value','pad_bytes']:
            self.assertIn('placeholder identifier', source_issues('int ' + word + ';'))
        self.assertEqual(source_issues('/* tmp2 goto */ char *s="g_data goto";'), [])

    def test_gotos_require_explicit_quirk_annotation(self):
        self.assertIn('unannotated goto', source_issues('goto done;'))
        self.assertEqual(source_issues('/* (sic) Keep original jump. */\ngoto done;'), [])

    def test_raw_hex_cannot_hide_in_concatenated_literals(self):
        for source in [r'char *s="\x90\x91\x92";',r'char *s="\x90" /* gap */ "\x91\x92";']:
            self.assertIn('raw hex string', source_issues(source))
        self.assertEqual(source_issues(r'char *s="\x1b[2J";'), [])

    def test_assembly_and_hex_tables_are_rejected(self):
        for word in ['asm','_asm','__asm','__asm__','__emit__','_emit']:
            self.assertTrue(source_issues(word + '();'))
        self.assertIn('raw hex table', source_issues('int bytes[]={0x90,0x91,0x92};'))
        self.assertTrue(source_issues('#pragma codeseg X\n'))

    def test_tokens_preserve_literals_and_operators(self):
        source = 'char *s="http://example/*text*/"; a++;'
        self.assertIn('"http://example/*text*/"', c_tokens(source))
        self.assertNotEqual(c_tokens('a++'), c_tokens('a + +'))
        self.assertEqual(c_tokens('a /* comment */ + b'), c_tokens('a+b'))

    def test_mask_keeps_offsets_and_ignores_braces_in_literals(self):
        source = '"{\\\"}" /* } */\nvoid x(void) {}'
        self.assertEqual(len(masked(source)), len(source))
        self.assertEqual([f['name'] for f in functions(source)], ['x'])

class ContractMutationTests(unittest.TestCase):
    def setUp(self):
        self.scratch = tempfile.TemporaryDirectory(dir=Path(__file__).resolve().parent)
        self.addCleanup(self.scratch.cleanup)
        self.root = Path(self.scratch.name)
        (self.root / 'src').mkdir()
        self.path = self.root / 'src/TEST.C'
        self.source = ('/*\n * TEST.C - Audit fixture.\n */\n'
                       'struct item {\n int field; /* +0x00 field */\n};\n'
                       '/* Return zero.\n * Original address: 0002:0000.\n */\n'
                       'int entry(void) { return 0; }\n')
        self.path.write_text(self.source)
        self.info = dict(source='src/TEST.C', banner_files=['src/TEST.C'],
                         addresses={'entry': [2, 0]}, format='NE', function_count=1,
                         layouts=[dict(tag='item', fields={'field': 0})], field_count=1,
                         header_token_sha256={},
                         polished_token_sha256=hashlib.sha256('\n'.join(c_tokens(self.source)).encode()).hexdigest())
        self.root_patch = patch.object(audit, 'ROOT', self.root)
        self.root_patch.start()
        self.addCleanup(self.root_patch.stop)

    def rejects(self, old, new):
        self.path.write_text(self.source.replace(old, new))
        with self.assertRaises(ValueError):
            audit.verify_source(self.info)

    def test_complete_contract_passes(self):
        self.assertEqual(audit.verify_source(self.info), (1, 1))

    def test_removed_function_comment_fails(self):
        self.rejects('Original address: 0002:0000.', 'Address omitted.')

    def test_wrong_function_address_fails(self):
        self.rejects('0002:0000', '0002:0001')

    def test_wrong_struct_offset_fails(self):
        self.rejects('+0x00', '+0x01')

    def test_missing_struct_offset_fails(self):
        self.rejects('/* +0x00 field */', '/* field */')

    def test_new_function_without_manifest_entry_fails(self):
        self.path.write_text(self.source + 'int added(void) { return 1; }')
        with self.assertRaises(ValueError):
            audit.verify_source(self.info)

    def test_changed_message_constant_fails(self):
        header = self.root / 'src/TEST.H'
        header.write_text('/*\n * TEST.H - Fixture.\n */\n#define MESSAGE 1\n')
        self.info['banner_files'].append('src/TEST.H')
        self.info['header_token_sha256']['src/TEST.H'] = hashlib.sha256('\n'.join(c_tokens(header.read_text())).encode()).hexdigest()
        audit.verify_source(self.info)
        header.write_text(header.read_text().replace('MESSAGE 1', 'MESSAGE 2'))
        with self.assertRaises(ValueError):
            audit.verify_source(self.info)

if __name__ == '__main__':
    unittest.main()
