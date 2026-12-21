// The settings page's decisions (src/pkjs/habits-page.js): which slots show, which one Add
// takes, what is saved. Runs the function as the page does, from its source text.
const test = require('node:test');
const assert = require('node:assert/strict');
const page = require('../src/pkjs/habits-page');
const { SEED, toMessage } = require('../src/pkjs/settings');

const createHabitSlots = new Function(`return ${page.createHabitSlots.toString()}`)();
const SEED_NAMES = SEED.map((habit) => habit.name);
const EIGHT = ['A', 'B', 'C', 'D', 'E', 'F', 'G', 'H'];

test('only slots with a habit show, each headed by its name', () => {
  const slots = open(SEED_NAMES);
  assert.deepEqual(shown(slots), [0, 1, 2, 3, 4, 5]);
  assert.equal(slots.heading(0, 'Read'), 'Read');
  assert.equal(slots.heading(0, 'Read more'), 'Read more'); // follows the field
  assert.equal(slots.heading(0, ' '), 'Read'); // what an emptied name is saved as
  slots.add();
  assert.equal(slots.heading(6, ''), 'New habit');
});

test('Add shows an empty slot below the last habit, up to eight', () => {
  const slots = open(SEED_NAMES);
  assert.equal(slots.addState(), 'add');
  assert.equal(slots.add(), 6);
  assert.equal(slots.addState(), 'add');
  assert.equal(slots.add(), 7);
  assert.equal(slots.addState(), 'full');
  assert.equal(slots.add(), -1);
});

test('Add takes a gap higher up only when nothing is free below the last habit', () => {
  const slots = open(['A', '', '', 'D', '', 'F', '', 'H']);
  assert.deepEqual([slots.add(), slots.add(), slots.add(), slots.add()], [1, 2, 4, 6]);
  assert.equal(open(['A', '', 'C', '', '', '', '', '']).add(), 3);
});

test('Remove hides the habit and saves its slot empty, whatever its field holds', () => {
  const slots = open(SEED_NAMES);
  slots.remove(1);
  assert.deepEqual(shown(slots), [0, 2, 3, 4, 5]);
  assert.equal(slots.namesToSave(SEED_NAMES)[1], '');
});

test('Add never takes a slot removed on this page: that would inherit its history', () => {
  const slots = open(EIGHT);
  slots.remove(2);
  assert.equal(slots.addState(), 'saveFirst');
  assert.equal(slots.add(), -1);

  const seeded = open(SEED_NAMES);
  seeded.remove(5);
  assert.deepEqual([seeded.add(), seeded.add(), seeded.add()], [6, 7, -1]);
  assert.equal(seeded.addState(), 'saveFirst');
});

test('Add never takes a slot whose removal has not reached the watch', () => {
  const names = ['', 'B', 'C', 'D', 'E', 'F', 'G', 'H'];
  const used = EIGHT.map(() => true);
  assert.equal(createHabitSlots(names, used).addState(), 'saveFirst');
  assert.equal(open(names).add(), 0); // acknowledged: free again
});

test('a saved habit has a history even when its slot is not marked as used', () => {
  const slots = createHabitSlots(EIGHT, EIGHT.map(() => false));
  slots.remove(6);
  assert.equal(slots.addState(), 'saveFirst');
});

test('a new habit removed again leaves its slot free', () => {
  const slots = open(['A', 'B', 'C', 'D', 'E', 'F', 'G', '']);
  assert.equal(slots.add(), 7);
  assert.equal(slots.isNew(7), true);
  assert.equal(slots.isNew(0), false);
  slots.remove(7);
  assert.equal(slots.add(), 7);
});

test('an emptied name keeps the old one; a new habit without a name is not added', () => {
  const slots = open(SEED_NAMES);
  slots.add();
  const typed = ['', '  ', 'Yoga', 'Journal', 'No social media', 'Water', ' ', ''];
  assert.deepEqual(slots.namesToSave(typed),
    ['Read', 'Meditate', 'Yoga', 'Journal', 'No social media', 'Water', '', '']);
});

test('two habits removed and two added in one save all reach the message', () => {
  const slots = open(SEED_NAMES);
  slots.remove(0);
  slots.remove(3);
  slots.add();
  slots.add();
  const names = slots.namesToSave([...SEED_NAMES.slice(0, 6), 'Swim', 'Draw']);

  const values = Object.fromEntries(names.map((value, i) => [`Name[${i}]`, { value }]));
  const msg = toMessage(values, { Name: 0, Color: 8, MaxLevel: 16, Format: 24 });
  assert.deepEqual(names.map((_, i) => msg[i]),
    ['', 'Meditate', 'Stretch', '', 'No social media', 'Water', 'Swim', 'Draw']);

  assert.deepEqual(shown(open(names)), [1, 2, 4, 5, 6, 7]); // reopened
});

test('the sources copied into the page survive Clay\'s String.replace', () => {
  for (const fn of [page.habitsPage, page.createHabitSlots]) {
    assert.doesNotMatch(fn.toString(), /\$[$&`'"]/);
  }
});

// The page opened on names the watch has too.
function open(names) {
  return createHabitSlots(names, names.map((name) => name !== ''));
}

function shown(slots) {
  return EIGHT.map((_, i) => i).filter(slots.isShown);
}
