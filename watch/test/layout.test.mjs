import test from 'node:test';
import assert from 'node:assert/strict';
import { restLayout, newFrame, blend, drawShape, easeInOut, SAFE_TOP, SAFE_BOTTOM, STRIP_LEFT, STRIP_W } from '../src/embeddedjs/layout.js';

const PROGRESS = [0, 0.25, 0.5, 0.75, 1];

// Every scanline drawShape draws for a row, as {y, left, right}.
function scanlines(row) {
  const lines = [];
  const render = {
    fillRectangle(color, x, y, w, h) {
      assert.ok(w > 0 && h > 0);
      for (let i = 0; i < h; i++) lines.push({ y: y + i, left: x, right: x + w });
    }
  };
  drawShape(render, 0, row.top, row.bottom, row.selected);
  return lines;
}

function insideCircle(x, y, r) {
  return Math.hypot(x - 130, y - 130) <= r;
}

for (const count of [6, 8]) {
  for (let k = 0; k < count - 1; k++) {
    for (const [from, to] of [[k, k + 1], [k + 1, k]]) {
      test(`${count} habits, ${from + 1} → ${to + 1}: rows stay inside the circle`, () => {
        const [a, b] = [restLayout(count, from), restLayout(count, to)];
        for (const p of PROGRESS) {
          const frame = blend(newFrame(), a, b, p);
          for (const row of frame.rows.filter((r) => r.visible)) {
            const lines = scanlines(row);
            assert.equal(new Set(lines.map((l) => l.y)).size, row.bottom - row.top); // no line skipped
            for (const { y, left, right } of lines) {
              for (const [x, yy] of [[left, y], [right, y], [left, y + 1], [right, y + 1]]) {
                assert.ok(insideCircle(x, yy, 124), `(${x}, ${yy}) at p=${p}`);
              }
            }
          }
        }
      });
    }
  }
}

test('at rest the selected row is in the safe band, and the strip is 176 px, centred', () => {
  for (let count = 1; count <= 8; count++) {
    for (let sel = 0; sel < count; sel++) {
      const layout = restLayout(count, sel);
      const { rows } = blend(newFrame(), layout, layout, 1);
      assert.ok(rows[sel].top >= SAFE_TOP && rows[sel].bottom <= SAFE_BOTTOM, `${sel + 1} of ${count}: ${rows[sel].top}`);
      assert.equal(rows[sel].bottom - rows[sel].top, 66);
      assert.equal(rows[sel].markX[3], 130);
      assert.ok(Math.abs(rows[sel].markX[6] - rows[sel].markX[0] - (6 * 176) / 7) <= 1);
      if (sel < count - 1) assert.ok(rows[sel + 1].bottom <= 240, 'the next row is whole');
    }
  }
  assert.equal(STRIP_W, 176);
  assert.equal(STRIP_LEFT * 2 + STRIP_W, 260);
});

// The header and the list's top per selection, as the design canvas lays them out.
test('the header: large on the first three, small on the 4th, gone from the 5th', () => {
  const layouts = [0, 1, 2, 3, 4, 5].map((sel) => restLayout(6, sel));
  assert.deepEqual(layouts.map((l) => l.large), [true, true, true, false, false, false]);
  assert.deepEqual(layouts.map((l) => l.rows[0].top), [78, 78, 78, 46, 14, -12]);
  const frames = layouts.map((l) => blend(newFrame(), l, l, 1));
  assert.deepEqual(frames.map((f) => f.titleVisible), [true, true, true, true, false, false]);
  assert.deepEqual(frames.map((f) => [f.up, f.down]), [[-1, 4], [-1, 4], [-1, 4], [-1, 5], [-1, -1], [0, -1]]);
});

test('no habits: a layout without rows', () => {
  const frame = blend(newFrame(), restLayout(0, 0), restLayout(0, 0), 1);
  assert.equal(frame.count, 0);
  assert.ok(frame.titleVisible && frame.large);
});

test('looks switch halfway, positions end exactly', () => {
  const [a, b] = [restLayout(6, 2), restLayout(6, 3)];
  const early = blend(newFrame(), a, b, 0.49);
  const late = blend(newFrame(), a, b, 0.5);
  assert.deepEqual([early.large, early.rows[2].selected, early.rows[3].selected], [true, true, false]);
  assert.deepEqual([late.large, late.rows[2].selected, late.rows[3].selected], [false, false, true]);
  const end = blend(newFrame(), a, b, 1);
  assert.deepEqual(end.rows.map((r) => [r.top, r.bottom]), [[46, 74], [78, 106], [110, 138], [142, 208], [212, 240], [244, 272]]);
});

test('easing', () => {
  assert.deepEqual([0, 0.25, 0.5, 0.75, 1].map(easeInOut), [0, 0.0625, 0.5, 0.9375, 1]);
});
