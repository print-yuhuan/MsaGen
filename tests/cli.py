"""Exercise the packaged CLI in disposable directories without shared settings."""
import ctypes
import hashlib
import json
from pathlib import Path
import subprocess
import re
import shlex
import sys
import tempfile
import unittest
from zipfile import ZipFile, ZIP_DEFLATED

PROGRAM = Path(sys.argv.pop(1)).resolve()
BASE = ['--lsl', 9, '--usl', 11, '--seed', 123]


def workbook(path, value='11.1', fmt=0, formula=False, state='hidden', long=False):
    # Minimal OPC workbook. Keep cells as written so cached formula values are testable.
    root = 'http://schemas.openxmlformats.org/officeDocument/2006/relationships'
    main = 'http://schemas.openxmlformats.org/spreadsheetml/2006/main'
    def relations(entries):
        return ('<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">' +
                ''.join(f'<Relationship Id="r{i}" Type="{root}/{k}" Target="{v}"/>'
                        for i, (k, v) in enumerate(entries)) + '</Relationships>')

    def sheet(start):
        rows = []
        if long:
            rows.append(['Operator', 'Part', 'Trial', 'Measurement', 'RecordDate'])
            for i in range(4):
                for j in range(5):
                    rows.append(['AABB'[i], j+1, i%2+1, start+j+i/10, '46381'])
        else:
            rows.append(['', 1, 2, 3, 4, 5])
            for i in range(4):
                rows.append(['AABB'[i], *[start+j+i/10 for j in range(5)]])
        xml = f'<worksheet xmlns="{main}"><sheetData>'
        for r, row in enumerate(rows, 1):
            xml += f'<row r="{r}">'
            for j, v in enumerate(row):
                ref = chr(65+j)+str(r)
                if not long and ref == 'C3' and start == 10:
                    xml += f'<c r="{ref}" s="1">' + ('<f>10+1</f>' if formula else '') + f'<v>{value}</v></c>'
                elif long and j == 4 and r > 1:
                    xml += f'<c r="{ref}" s="1"><v>{v}</v></c>'
                elif isinstance(v, str):
                    xml += f'<c r="{ref}" t="inlineStr"><is><t>{v}</t></is></c>'
                else:
                    xml += f'<c r="{ref}"><v>{v}</v></c>'
            xml += '</row>'
        return xml + '</sheetData></worksheet>'
    with ZipFile(path, 'w', compression=ZIP_DEFLATED) as out:
        out.writestr('[Content_Types].xml',
                     '<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">'
                     '<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>'
                     '<Default Extension="xml" ContentType="application/xml"/></Types>')
        out.writestr('_rels/.rels', relations([('officeDocument', 'xl/workbook.xml')]))
        out.writestr('xl/workbook.xml',
                     f'<workbook xmlns="{main}" xmlns:r="{root}"><sheets>'
                     f'<sheet name="草稿" state="{state}" sheetId="1" r:id="r0"/>'
                     '<sheet name="测量" sheetId="2" r:id="r1"/></sheets></workbook>')
        out.writestr('xl/_rels/workbook.xml.rels', relations([
            ('worksheet', 'draft.xml'), ('worksheet', 'data.xml'), ('styles', 'styles.xml')]))
        out.writestr('xl/styles.xml', f'<styleSheet xmlns="{main}">'
                     '<numFmts count="2"><numFmt numFmtId="164" formatCode="yyyy-mm-dd"/>'
                     '<numFmt numFmtId="165" formatCode="0.00&quot; mm&quot;"/></numFmts>'
                     f'<cellXfs count="2"><xf numFmtId="0"/><xf numFmtId="{fmt}"/></cellXfs></styleSheet>')
        out.writestr('xl/draft.xml', sheet(100))
        out.writestr('xl/data.xml', sheet(10))


class Cli(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.base = Path(temp.name)
        self.xlsx = self.base/'样本.xlsx'

    def invoke(self, *args):
        return subprocess.run([PROGRAM, *map(str, args)], capture_output=True, cwd=self.base, timeout=45)

    def run_cli(self, *args, error=False):
        isolated = '--replay-report' in args or '--open-study' in args
        p = self.invoke(*args) if isolated else self.invoke('--no-config', *args)
        msg = p.stderr.decode('utf8')
        if error:
            self.assertIn(p.returncode, (1, 2), (args, p.stdout[:500], msg))
            self.assertTrue(msg.strip(), args)
            return msg
        self.assertEqual(p.returncode, 0, msg)
        return json.loads(p.stdout)

    def test_identity(self):
        version = self.invoke('--version')
        self.assertEqual((version.returncode, version.stderr), (0, b''))
        banner = version.stdout.decode('utf8').strip()
        self.assertRegex(banner, r'^MsaGen CLI v\d+\.\d+$')
        self.assertEqual(self.invoke('--help').stdout.decode('utf8').splitlines()[0], banner)
        label = banner.split()[-1]
        self.assertEqual(list(self.base.iterdir()), [])
        name = '测量 [[A]] [VERSION] [SEED]'
        for suffix in ('', '_001'):
            result = self.run_cli(*BASE, '--filename', name, '--output-directory', self.base,
                                  '--report', 'record' + suffix + '.json',
                                  '--comparison-report', 'result' + suffix + '.html')
            data = self.base / f'测量 [A] {label} 123{suffix}.csv'
            self.assertEqual(Path(result['output']), data)
            record = json.loads((self.base / f'record{suffix}.json').read_bytes())
            self.assertEqual(record['version'], label)
            self.assertEqual(record['export']['data_path'], data.name)
            self.assertEqual(record['config']['output']['directory'], '')
            self.assertNotIn(str(self.base), json.dumps(record, ensure_ascii=False))
            self.assertIn('MsaGen ' + label, (self.base / f'result{suffix}.html').read_text('utf8'))
        self.run_cli('--batch', data, '--report', 'summary.json')
        self.assertEqual(json.loads((self.base/'summary.json').read_bytes())['version'], label)

    def test_rejected_arguments_write_nothing(self):
        for args in [('--version=false',), ('--init', '--no-config'), ('--output=',),
                     ('--max-attempts', '0'), ('--run-seed', '0'), ('--parts', 11),
                     ('--operators', 1), ('--replicates', 4), ('--seed', 2**63),
                     ('--seed', -(2**63)-1), ('--ndc', 'target:1.2'), ('--grr', 'between:7:2'),
                     ('--lsl', 'nan'), ('--center', 'inf'), ('--decimal-places', 11),
                     ('--appendix',), ('--unit', 'mm'), ('--columns', '1,2,3,4'),
                     ('--input-encoding', 'auto'), ('--batch', 'missing.csv'),
                     ('--sheet', '未指定工作簿'), ('--report', 'same.csv', '--output', 'same.csv'),
                     ('--input', 'a.csv', '--output', 'b.csv')]:
            with self.subTest(args=args):
                p = self.invoke('--no-config', *args)
                self.assertEqual(p.returncode, 2, p.stderr)
                self.assertTrue(p.stderr.decode('utf8').strip())
                self.assertFalse(p.stdout)
                self.assertEqual(list(self.base.iterdir()), [])

    def test_record_parse_errors(self):
        for content, hint in [(b'{"matrix": ]', '字节'), (b'{"n":1e999}', '数值范围')]:
            with self.subTest(content=content):
                file = self.base/'研究记录.json'
                file.write_bytes(content)
                error = self.run_cli('--open-study', file, error=True)
                self.assertIn(file.name, error)
                self.assertIn(hint, error)
                self.assertNotIn('json.exception', error)
                self.assertEqual(file.read_bytes(), content)

    def test_input_and_output_protection(self):
        path = self.base / '原始 数据.csv'
        self.run_cli(*BASE, '--output', path)
        content = path.read_bytes()
        alias = self.base / 'sub' / '..' / path.name
        (self.base/'sub').mkdir()
        self.run_cli(*BASE, '--output', path, error=True)
        self.run_cli('--input', path, '--report', alias, '--overwrite', error=True)
        self.run_cli('--input', path, '--report', path, '--overwrite', error=True)
        self.assertEqual(path.read_bytes(), content)
        self.assertFalse(list(self.base.rglob('*.tmp')))

    def test_matrix_design(self):
        path = self.base/'unlabeled.csv'
        lines = [','.join(str(i+j) for j in range(5)) for i in range(6)]
        path.write_text('\n'.join(lines), encoding='ascii')
        self.assertIn('--replicates', self.run_cli('--input', path, error=True))
        for repeats in (2, 3):
            d = self.run_cli('--input', path, '--replicates', repeats)
            self.assertEqual(d['design']['operators'], 6 // repeats)
            self.assertEqual(d['design']['replicates'], repeats)
            self.assertEqual(d['metrics']['mean'], 4.5)
        for invalid in ('', '1,2,3,4\n'*4, '1,2,3,4,5\n'*10,
                        '1,2,3,4,5\n'*3 + '1,2,3,4', '1,2,3,4,NaN\n'*4):
            with self.subTest(invalid=invalid[:30]):
                path.write_text(invalid, encoding='ascii')
                self.run_cli('--input', path, error=True)
        path.write_bytes(b' '*((4 << 20) + 1))
        self.assertIn('上限', self.run_cli('--input', path, error=True))

    def test_manifest_validation(self):
        manifest = self.base/'list.json'
        for text in ['[]', '{}', '[{"file":""}]', '[{"file":"a.csv","unit":null}]',
                     '[{"file":"a.csv","file":"b.csv"}]', '[{"file":"a.csv","replicates":2.5}]',
                     '[{"file":"a.csv","unknown":true}]', '[{"file":"a.csv","encoding":"x"}]',
                     json.dumps([{'file': 'a.csv'}] * 257)]:
            with self.subTest(text=text[:80]):
                manifest.write_text(text, encoding='utf8')
                self.run_cli('--batch-manifest', manifest, '--report', 'summary.json', error=True)
                self.assertFalse((self.base/'summary.json').exists())

    def test_documented_workflow(self):
        root = Path(__file__).resolve().parents[1]
        banner = self.invoke('--version').stdout.decode('utf8').strip().split()[-1]
        for doc in [root/'README.md', root/'THIRD_PARTY_NOTICES.md', *sorted((root/'docs').glob('*.md'))]:
            content = doc.read_text('utf8')
            self.assertIn('MsaGen ' + banner, content.splitlines()[0], doc.name)
            for uri in re.findall(r'\]\(([^)]+)\)', content):
                if uri.startswith('https://'):
                    if '/MsaGen/releases/download/' in uri:
                        self.assertIn('/download/' + banner + '/', uri)
                    continue
                local = (doc.parent/uri.split('#')[0]).resolve()
                self.assertTrue(local.is_relative_to(root) and local.exists(), (doc.name, uri))
        text = '\n'.join((root/name).read_text('utf8') for name in ('README.md', 'docs/cli.md'))
        commands = re.findall(r'(?m)^\.\\MsaGen-cli\.exe (.+)$', text)
        self.assertGreaterEqual(len(commands), 7)
        examples = [json.loads(s) for s in re.findall(r'```json\n(.*?)\n```', text, re.S)]
        manifest, = [x for x in examples if isinstance(x, list) and x and 'file' in x[0]]
        (self.base/'list.json').write_text(json.dumps(manifest), encoding='utf8')
        for command in commands:
            args = shlex.split(command)
            self.assertTrue('--no-config' in args or
                            args[0] in ('--help', '--version', '--open-study', '--replay-report'))
            p = self.invoke(*args)
            self.assertEqual(p.returncode, 0, (args, p.stderr.decode('utf8')))
        self.assertEqual((self.base/'data.csv').read_bytes(), (self.base/'restored.csv').read_bytes())
        batch = json.loads((self.base/'grouped.json').read_bytes())
        self.assertEqual((len(batch['groups']), batch['completed']), (1, 2))
        doc = (root/'docs/fields.md').read_text('utf8')
        cfg = json.loads((self.base/'generated.json').read_bytes())['config']

        def paths(obj, prefix=''):
            for key, value in obj.items():
                name = prefix + key
                if isinstance(value, dict):
                    yield from paths(value, name + '.')
                else:
                    yield name

        for field in paths(cfg):
            self.assertIn('`' + field + '`', doc)

    def test_exact_percent(self):
        for method, k in [('crossed_xbarr', 15), ('crossed_anova', 33)]:
            with self.subTest(method=method):
                path = self.base/'exact.csv'
                path.write_text(('0,0,0,0,0\n'+','.join([str(k)]*5)+'\n')*2)
                d = self.run_cli('--input', path, '--method', method, '--interaction', 'include',
                                 '--grr', 'at_most:100', '--analysis-tolerance', '1')
                m = d['metrics']
                self.assertEqual(m['GRR'], m['TV'])
                self.assertEqual(m['GRR_pct'], 100)
                self.assertTrue(d['checks']['GRR_pct'])
                self.assertGreater(m['PT_pct'], 100)
                if 'anova' in m:
                    self.assertEqual(m['anova']['study_variation_pct']['GRR'], 100)

    def test_dates(self):
        for fmt, formula in [(14, False), (22, True), (164, False), (164, True), (46, False)]:
            with self.subTest(fmt=fmt, formula=formula):
                workbook(self.xlsx, '46381', fmt, formula)
                msg = self.run_cli('--input', self.xlsx, '--sheet', '测量', error=True)
                self.assertIn('测量', msg)
                self.assertIn('C3', msg)
        for fmt in [0, 165]:
            workbook(self.xlsx, '46381', fmt)
            self.assertEqual(self.run_cli('--input', self.xlsx, '--sheet', '测量')['metrics']['maximum'], 46381)
        workbook(self.xlsx, '', 0, True)
        self.assertIn('缓存', self.run_cli('--input', self.xlsx, '--sheet', '测量', error=True))
        workbook(self.xlsx, fmt=164, long=True)
        self.assertEqual(self.run_cli('--input', self.xlsx, '--sheet', '测量')['metrics']['mean'], 12.15)

    def test_source(self):
        for state in ['hidden', 'veryHidden']:
            workbook(self.xlsx, state=state)
            js = self.base/'analysis.json'
            d = self.run_cli('--input', self.xlsx, '--report', js, '--overwrite')
            self.assertEqual(d['metrics']['mean'], 12.15)
            source = json.loads(js.read_bytes())['source']
            self.assertEqual(source, d['source'])
            self.assertEqual(source['sheet'], '测量')
            self.assertEqual(source['sha256'], hashlib.sha256(self.xlsx.read_bytes()).hexdigest())
            self.assertEqual(source['file'], self.xlsx.name)
            self.assertEqual(self.run_cli('--input', self.xlsx, '--sheet', '草稿')['metrics']['mean'], 102.15)
        workbook(self.xlsx, state='visible')
        self.assertIn('--sheet', self.run_cli('--input', self.xlsx, error=True))

    def test_encoding(self):
        self.run_cli(*BASE, '--encoding', 'ansi', '--output', 'ansi.csv')
        self.assertEqual(self.run_cli('--input', 'ansi.csv', '--input-encoding', 'ansi')['source']['encoding'],
                         'ansi')
        if sys.platform != 'win32' or ctypes.windll.kernel32.GetACP() == 936:
            # C3 B7 encodes different operator names in GBK and UTF-8.
            self.run_cli(*BASE, '--operator-a', '梅', '--encoding', 'ansi', '--output', 'case.csv')
            self.assertIn('--input-encoding', self.run_cli('--input', 'case.csv', error=True))
            for encoding, name in [('ansi', '梅'), ('utf-8', '÷')]:
                d = self.run_cli('--input', 'case.csv', '--input-encoding', encoding)
                self.assertEqual(d['design']['operator_names'][0], name)
        for enc in ('utf-8-sig', 'utf-16-le-bom', 'utf-16-be-bom'):
            self.run_cli(*BASE, '--operator-a', '梅', '--encoding', enc, '--output', enc+'.csv')
            self.assertEqual(self.run_cli('--input', enc+'.csv')['design']['operator_names'][0], '梅')
            self.assertIn('BOM', self.run_cli('--input', enc+'.csv', '--input-encoding', 'ansi', error=True))
        for malformed in (b'\xff\xfe1', b'\xef\xbb\xbf\xff', b'\xfe\xff\x00\x00'):
            (self.base/'bad.csv').write_bytes(malformed)
            self.assertIn('BOM', self.run_cli('--input', 'bad.csv', error=True))

    def test_invalid_report(self):
        self.run_cli(*BASE, '--output', 'data.csv', '--report', 'r.json',
                     '--comparison-report', 'report.docx', error=True)
        self.assertEqual(list(self.base.iterdir()), [])

    def test_unicode_error(self):
        for n in range(77, 82):
            (self.base/'bad.csv').write_text('1,2,3,' + 'x'*n + '录入错误🔧,5\n', encoding='utf8')
            msg = self.run_cli('--input', 'bad.csv', error=True)
            self.assertIn('4 列', msg)
            self.assertNotIn('�', msg)

    def test_column_mapping(self):
        table = self.base/'仪器.csv'
        text = '零件,读数,员工,试次,日期\n' + ''.join(
            f'{j+1},{10+j+i/10},{"甲甲乙乙"[i]},{i%2+1},2026-12-25\n'
            for i in range(4) for j in range(5))
        table.write_text(text, encoding='utf-8-sig')
        d = self.run_cli('--input', table, '--columns', '3,1,4,2', '--report', 'a.json')
        self.assertAlmostEqual(d['metrics']['mean'], 12.15)
        self.assertEqual(d['source']['columns']['Measurement'], 2)
        self.assertIn('多个字段', self.run_cli('--input', table, '--columns', '3,1,4,1', error=True))
        table.write_text(text.replace('1,10.0,甲,1', '1,10.0,甲,2'), encoding='utf-8-sig')
        self.assertIn('重复', self.run_cli('--input', table, '--columns', '3,1,4,2', error=True))
        self.assertFalse(self.run_cli('--open-study', 'a.json')['can_restore'])
        self.run_cli('--replay-report', 'a.json', '--output', 'x.csv', error=True)
        self.assertFalse((self.base/'x.csv').exists())

    def test_appendix(self):
        self.run_cli(*BASE, '--method', 'crossed_anova', '--confidence', 'true',
                     '--misclassification', 'true', '--confidence-bound', 'lower',
                     '--output', 'a.csv', '--report', 'a.json',
                     '--comparison-report', 'result.HTML', '--appendix')
        saved = self.run_cli('--open-study', 'a.json', '--comparison-report', 'core.htm')
        self.assertTrue(saved['can_restore'])
        report = (self.base/'result.HTML').read_text(encoding='utf8')
        core = (self.base/'core.htm').read_text(encoding='utf8')
        self.assertEqual(report.count('<section class="sheet"'), 5)
        self.assertEqual(core.count('<section class="sheet"'), 4)
        self.assertIn('单侧下限', report)
        self.assertIn('误分类概率', report)
        self.assertIn(saved['study_id'], report)
        self.assertNotIn('id="inference"', core)
        self.run_cli('--input', 'a.csv', '--comparison-report', 'x.html', '--appendix')
        self.assertNotIn('id="inference"', (self.base/'x.html').read_text(encoding='utf8'))

    def test_batch(self):
        self.run_cli(*BASE, '--output', 'a.csv')
        workbook(self.xlsx, value='46381', fmt=14)
        batch = ['--batch', 'a.csv', '--batch', self.xlsx, '--report', 'batch.json']
        notice = self.run_cli(*batch, error=True)
        self.assertIn('失败 1 项', notice)
        self.assertIn('batch.json', notice)
        doc = json.loads((self.base/'batch.json').read_bytes())
        self.assertEqual((doc['completed'], doc['failed']), (1,1))
        self.assertIn('C3', doc['failures'][0]['reason'])
        self.assertEqual(doc['items'][0]['metrics'], self.run_cli('--input','a.csv')['metrics'])
        self.run_cli(*batch, error=True)
        self.assertEqual(doc, json.loads((self.base/'batch.json').read_bytes()))
        manifest = [{'file':'a.csv','unit':u} for u in ['mm','mm','cm','','']]
        (self.base/'list.json').write_text(json.dumps(manifest))
        self.run_cli('--batch-manifest', 'list.json', '--report', 'grouped.json')
        groups = json.loads((self.base/'grouped.json').read_bytes())['groups']
        self.assertEqual([len(g['trend']) for g in groups], [2,0,0,0])

    def test_roundtrip(self):
        for ext in ('csv', 'xlsx'):
            self.run_cli(*BASE, '--output', 'study.'+ext, '--report', ext+'.json',
                         '--csv-format', 'long', '--run-order', 'all', '--run-seed', 7,
                         '--store-standard-order', 'true')
            self.run_cli('--input', 'study.'+ext, '--report', ext+'-checked.json')
            raw = json.loads((self.base/(ext+'.json')).read_bytes())
            self.assertEqual(raw['matrix'], json.loads((self.base/(ext+'-checked.json')).read_bytes())['matrix'])
            self.run_cli('--replay-report', ext+'.json', '--output', 'copy.'+ext)
            self.assertEqual((self.base/('study.'+ext)).read_bytes(), (self.base/('copy.'+ext)).read_bytes())
            raw['export']['sha256'] = '0'*64
            (self.base/'bad.json').write_text(json.dumps(raw))
            self.run_cli('--replay-report', 'bad.json', '--output', 'failure.'+ext, error=True)
            self.assertFalse((self.base/('failure.'+ext)).exists())


if __name__ == '__main__':
    unittest.main()
