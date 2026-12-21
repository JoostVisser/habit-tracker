// The log summary tool (tools/hz-summary.mjs): plan WATCH-1S Behaviour 6.
import test from 'node:test';
import assert from 'node:assert/strict';
import { execFileSync, spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';

const tool = fileURLToPath(new URL('../tools/hz-summary.mjs', import.meta.url));
const fixture = fileURLToPath(new URL('./fixtures/hz1-sample.log', import.meta.url));

test('summarises the sample log per kind, with heap and warnings', () => {
  const out = execFileSync('node', [tool, fixture], { encoding: 'utf8' });
  assert.equal(
    out,
    [
      'kind    tweens  cut  gap med/max  draw med/max  drop  lat med',
      'down         1    0        33/81         10/14     3       12',
      'up           1    1        34/34         11/12     0        8',
      'select       1    0          -/-         13/13     0       10',
      'all          3    1        33/81         11/14     3       10',
      'heap start 100000 B (81.6%) · low 90000 B (73.5%) · total 122496 B',
      'WARN worst gap 81 > 70',
      ''
    ].join('\n')
  );
});

test('warns on a gap median over 40 and heap under 25 %, and handles heap na', () => {
  const log = [
    'HZ1 start arm=alloy heap=na total=na xs=1200/32768',
    'HZ1 f n=1 i=0 t=5 gap=5 draw=40',
    'HZ1 f n=1 i=1 t=50 gap=45 draw=40',
    'HZ1 tw n=1 kind=down src=btn cut=0 frames=2 dur=50 gap=45/45 draw=40/40 drop=0 lat=5'
  ].join('\n');
  const out = spawnSync('node', [tool], { input: log, encoding: 'utf8' }).stdout;
  assert.match(out, /^heap na · xs 1200\/32768$/m);
  assert.match(out, /^WARN gap median 45 > 40$/m);

  const lowHeap = 'HZ1 start arm=c heap=50000 total=122496 xs=na\nHZ1 heap low=20000 n=4\n';
  const out2 = spawnSync('node', [tool], { input: lowHeap, encoding: 'utf8' }).stdout;
  assert.match(out2, /^WARN heap low 16.3% < 25%$/m);
});

test('a log with no HZ1 lines exits 1 with "no HZ1 lines"', () => {
  const result = spawnSync('node', [tool], { input: 'hello\nworld\n', encoding: 'utf8' });
  assert.equal(result.status, 1);
  assert.equal(result.stderr.trim(), 'no HZ1 lines');
});
