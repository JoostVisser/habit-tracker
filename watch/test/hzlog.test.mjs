import test from 'node:test';
import assert from 'node:assert/strict';
import HzLog from '../src/embeddedjs/hzlog.js';
import { msBetween } from '../src/embeddedjs/clock.js';
import { sequence, play } from '../src/embeddedjs/demo.js';
import { summarise } from '../tools/hz-summary.mjs';

// Timers that run by hand: advance(ms) fires what is due.
function fakeTimers() {
  let now = 0;
  const due = new Set();
  return {
    schedule(callback, ms) {
      const timer = { callback, at: now + ms };
      due.add(timer);
      return () => due.delete(timer);
    },
    advance(ms) {
      const end = now + ms;
      for (;;) {
        const next = [...due].filter((t) => t.at <= end).sort((a, b) => a.at - b.at)[0];
        if (!next) break;
        now = next.at;
        due.delete(next);
        next.callback();
      }
      now = end;
    }
  };
}

function setUp(heaps = [5000]) {
  const lines = [];
  const timers = fakeTimers();
  const log = new HzLog({ print: (l) => lines.push(l), schedule: timers.schedule, heapFree: () => (heaps.length > 1 ? heaps.shift() : heaps[0]) });
  return { lines, timers, log };
}

test('frames and their tween, printed 300 ms after it', () => {
  const { lines, timers, log } = setUp([5000, 4000, 4500]);
  log.tweenStart('down', 'btn', 1000);
  log.frame(1002, 1010);
  log.frame(1035, 1047);
  log.frame(1118, 1124);
  log.tweenEnd(false);
  timers.advance(299);
  assert.deepEqual(lines, []);
  timers.advance(50);
  assert.deepEqual(lines, [
    'HZ1 f n=1 i=0 t=2 gap=2 draw=8',
    'HZ1 f n=1 i=1 t=35 gap=33 draw=12',
    'HZ1 f n=1 i=2 t=118 gap=83 draw=6',
    'HZ1 tw n=1 kind=down src=btn cut=0 frames=3 dur=124 gap=33/83 draw=8/12 drop=2 lat=2',
    'HZ1 heap low=4000 n=1'
  ]);
  assert.match(summarise(lines.join('\n')), /all +1 +0 +33\/83 +8\/12 +2 +2/);
});

test('a clock that steps by a second mid-tween does not show', () => {
  assert.deepEqual([[995, 1005], [995, 2005], [1995, 1005], [7, 7]].map(([a, b]) => msBetween(a, b)), [10, 10, 10, 0]);
});

test('a new tween stops the printing; nothing is lost or repeated', () => {
  const { lines, timers, log } = setUp();
  log.tweenStart('down', 'btn', 0);
  for (let i = 0; i < 9; i++) log.frame(i * 33, i * 33 + 5);
  log.tweenEnd(false);
  timers.advance(300);
  assert.equal(lines.length, 4);
  log.tweenStart('up', 'btn', 600);
  timers.advance(500);
  assert.equal(lines.length, 4);
  log.frame(600, 605);
  log.tweenEnd(true);
  timers.advance(1000);
  assert.deepEqual(lines.map((l) => l.replace(/(HZ1 \w+).*?(n=\d+)( i=\d+)?.*/, '$1 $2$3')), [
    ...[0, 1, 2, 3, 4, 5, 6, 7, 8].map((i) => `HZ1 f n=1 i=${i}`), 'HZ1 tw n=1', 'HZ1 f n=2 i=0', 'HZ1 tw n=2', 'HZ1 heap n=1'
  ]);
  assert.match(lines[11], /kind=up src=btn cut=1 frames=1/);
});

test('full buffers count the lost frames', () => {
  const { lines, timers, log } = setUp();
  log.tweenStart('down', 'btn', 0);
  for (let i = 0; i < 260; i++) log.frame(i, i);
  log.tweenEnd(false);
  log.tweenStart('up', 'btn', 300);
  log.frame(300, 305);
  log.tweenEnd(false);
  timers.advance(2000);
  assert.equal(lines.at(-1), 'HZ1 lost frames=5');
  assert.equal(lines.filter((l) => l.startsWith('HZ1 tw')).length, 1); // none for a tween without frames
});

test('other lines wait for a tween and its frames', () => {
  const { lines, timers, log } = setUp();
  log.note('first');
  assert.deepEqual(lines, ['first']);
  log.tweenStart('select', 'btn', 0);
  log.frame(0, 5);
  log.note('second');
  log.tweenEnd(false);
  timers.advance(1000);
  assert.equal(lines.at(-1), 'second');
  assert.equal(lines.length, 5);
});

test('the demo plays S1: 26 presses, then done', () => {
  const steps = sequence();
  assert.equal(steps.length, 26);
  assert.deepEqual(steps.filter(([wait]) => wait === 1500).length, 5);
  assert.deepEqual(steps.slice(-5), [[1500, 'up'], [150, 'up'], [150, 'up'], [150, 'up'], [150, 'up']]);
  const timers = fakeTimers();
  const pressed = [];
  let done = 0;
  play({ schedule: timers.schedule, press: (b) => pressed.push(b), done: () => done++ });
  timers.advance(60000);
  assert.deepEqual(pressed, steps.map(([, button]) => button));
  assert.equal(done, 1);
});

test('a stopped demo presses no more', () => {
  const timers = fakeTimers();
  const pressed = [];
  const stop = play({ schedule: timers.schedule, press: (b) => pressed.push(b), done: () => assert.fail() });
  timers.advance(2200);
  stop();
  timers.advance(60000);
  assert.equal(pressed.length, 2);
});
