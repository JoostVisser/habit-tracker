#!/usr/bin/env node
// Summarises the HZ1 log lines of a run: per tween kind and for all,
// the frame gaps, draw times, dropped frames and latency; then the heap; then the warnings.
// The line formats, the median and drop rules and the thresholds: docs/architecture.md,
// "Measuring frames".
// Usage: node tools/hz-summary.mjs <log>   (no file or "-": read stdin)
import { readFileSync, realpathSync } from 'node:fs';
import { pathToFileURL } from 'node:url';

const WARN_GAP_MEDIAN = 40;
const WARN_GAP_WORST = 70;
const WARN_HEAP_PERCENT = 25;
const LIST_KINDS = ['down', 'up', 'select'];
const OPTIONAL_KINDS = ['hop', 'open', 'close', 'month']; // left out when a run has none

if (process.argv[1] && import.meta.url === pathToFileURL(realpathSync(process.argv[1])).href) {
  const file = process.argv[2];
  const text = readFileSync(!file || file === '-' ? 0 : file, 'utf8');
  const out = summarise(text);
  if (out === null) {
    console.error('no HZ1 lines');
    process.exit(1);
  }
  console.log(out);
}

// Returns the summary as text, or null when the log has no HZ1 lines.
export function summarise(text) {
  const run = parse(text);
  if (run.lines === 0) return null;

  const optional = OPTIONAL_KINDS.filter((kind) => run.tweens.some((t) => t.kind === kind));
  const rows = [...LIST_KINDS, ...optional, 'all'].map((kind) => stats(kind, run));
  const out = [table(rows), heapLine(run)];
  if (run.lost > 0) out.push(`lost frames ${run.lost}`);
  out.push(...warnings(rows.at(-1), run));
  return out.filter(Boolean).join('\n');
}

// Frames are matched to their tween by n within one app start: n restarts at each start line.
function parse(text) {
  const run = { lines: 0, frames: new Map(), tweens: [], starts: [], heapLows: [], lost: 0 };
  let session = 0;
  for (const raw of text.split('\n')) {
    const match = raw.match(/HZ1 (\w+)(.*)$/);
    if (!match) continue;
    run.lines++;
    const [, type, rest] = match;
    const f = fields(rest);
    if (type === 'start') {
      session++;
      run.starts.push(f);
    } else if (type === 'f') {
      const key = `${session}:${f.n}`;
      if (!run.frames.has(key)) run.frames.set(key, []);
      run.frames.get(key).push({ i: num(f.i), gap: num(f.gap), draw: num(f.draw) });
    } else if (type === 'tw') {
      run.tweens.push({ key: `${session}:${f.n}`, kind: f.kind, cut: f.cut === '1', drop: num(f.drop), lat: num(f.lat) });
    } else if (type === 'heap') {
      run.heapLows.push(num(f.low));
    } else if (type === 'lost') {
      run.lost += num(f.frames) || 0;
    }
  }
  return run;
}

function stats(kind, run) {
  const tweens = run.tweens.filter((t) => kind === 'all' || t.kind === kind);
  const frames = tweens.flatMap((t) => run.frames.get(t.key) || []);
  const gaps = frames.filter((f) => f.i >= 1).map((f) => f.gap);
  const draws = frames.map((f) => f.draw);
  return {
    kind,
    tweens: tweens.length,
    cut: tweens.filter((t) => t.cut).length,
    gapMed: median(gaps),
    gapMax: max(gaps),
    drawMed: median(draws),
    drawMax: max(draws),
    drop: tweens.reduce((sum, t) => sum + (t.drop || 0), 0),
    latMed: median(tweens.map((t) => t.lat))
  };
}

function table(rows) {
  const header = ['kind', 'tweens', 'cut', 'gap med/max', 'draw med/max', 'drop', 'lat med'];
  const cells = rows.map((r) => [
    r.kind,
    r.tweens,
    r.cut,
    `${show(r.gapMed)}/${show(r.gapMax)}`,
    `${show(r.drawMed)}/${show(r.drawMax)}`,
    r.drop,
    show(r.latMed)
  ].map(String));
  const widths = header.map((h, c) => Math.max(h.length, ...cells.map((row) => row[c].length)));
  const line = (row) => row.map((cell, c) => (c === 0 ? cell.padEnd(widths[c]) : cell.padStart(widths[c]))).join('  ');
  return [line(header), ...cells.map(line)].join('\n');
}

function heapLine(run) {
  const start = run.starts[0];
  if (!start) return 'heap: no start line';
  const free = num(start.heap);
  const total = num(start.total);
  const xs = start.xs && start.xs !== 'na' ? ` · xs ${start.xs}` : '';
  if (free === null || total === null) return `heap na${xs}`;
  const low = Math.min(free, ...run.heapLows.filter((v) => v !== null));
  return `heap start ${free} B (${percent(free, total)}%) · low ${low} B (${percent(low, total)}%) · total ${total} B${xs}`;
}

function warnings(all, run) {
  const out = [];
  if (all.gapMed !== null && all.gapMed > WARN_GAP_MEDIAN) out.push(`WARN gap median ${all.gapMed} > ${WARN_GAP_MEDIAN}`);
  if (all.gapMax !== null && all.gapMax > WARN_GAP_WORST) out.push(`WARN worst gap ${all.gapMax} > ${WARN_GAP_WORST}`);
  const start = run.starts[0];
  const total = start ? num(start.total) : null;
  if (total && num(start.heap) !== null) {
    const low = Math.min(num(start.heap), ...run.heapLows.filter((v) => v !== null));
    const p = percent(low, total);
    if (p < WARN_HEAP_PERCENT) out.push(`WARN heap low ${p}% < ${WARN_HEAP_PERCENT}%`);
  }
  return out;
}

function fields(rest) {
  const f = {};
  for (const [, k, v] of rest.matchAll(/(\w+)=(\S+)/g)) f[k] = v;
  return f;
}

function num(v) {
  const n = Number(v);
  return v === undefined || v === 'na' || Number.isNaN(n) ? null : n;
}

// The median the C app logs: sorted[floor((k − 1) / 2)].
function median(values) {
  const v = values.filter((x) => x !== null).sort((a, b) => a - b);
  return v.length ? v[Math.floor((v.length - 1) / 2)] : null;
}

function max(values) {
  const v = values.filter((x) => x !== null);
  return v.length ? Math.max(...v) : null;
}

function percent(part, total) {
  return Math.round((1000 * part) / total) / 10;
}

function show(v) {
  return v === null ? '-' : String(v);
}
