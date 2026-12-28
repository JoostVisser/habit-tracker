// The settings page's decisions (src/pkjs/habits-page.js): which slots show, which one Add
// takes, what is saved. Runs the function as the page does, from its source text.
const test = require('node:test');
const assert = require('node:assert/strict');
const page = require('../src/pkjs/habits-page');
const { readBackup, writeBackup, missingLines } = require('../src/pkjs/backup-text');
const { buildConfig } = require('../src/pkjs/clay-config');
const { SEED, PALETTE, toMessage, escapeName } = require('../src/pkjs/settings');
const { messageKeys } = require('../package.json').pebble;

const createHabitSlots = new Function(`return ${page.createHabitSlots.toString()}`)();
const describeBackup = new Function(`return ${page.describeBackup.toString()}`)();
const SEED_NAMES = SEED.map((habit) => habit.name);
const TEN = ['A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J'];

test('only slots with a habit show, each headed by its name', () => {
  const slots = open(SEED_NAMES);
  assert.deepEqual(shown(slots), [0, 1, 2, 3, 4, 5]);
  assert.equal(slots.heading(0, 'Read'), 'Read');
  assert.equal(slots.heading(0, 'Read more'), 'Read more'); // follows the field
  assert.equal(slots.heading(0, ' '), 'Read'); // what an emptied name is saved as
  slots.add();
  assert.equal(slots.heading(6, ''), 'New habit');
});

test('Add shows an empty slot below the last habit, up to ten', () => {
  const slots = open(SEED_NAMES);
  assert.equal(slots.addState(), 'add');
  for (const slot of [6, 7, 8, 9]) {
    assert.equal(slots.addState(), 'add');
    assert.equal(slots.add(), slot);
  }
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
  const slots = open(TEN);
  slots.remove(2);
  assert.equal(slots.addState(), 'saveFirst');
  assert.equal(slots.add(), -1);

  const seeded = open(SEED_NAMES);
  seeded.remove(5);
  assert.deepEqual([6, 7, 8, 9, 5].map(() => seeded.add()), [6, 7, 8, 9, -1]);
  assert.equal(seeded.addState(), 'saveFirst');
});

test('Add never takes a slot whose removal has not reached the watch', () => {
  const names = ['', 'B', 'C', 'D', 'E', 'F', 'G', 'H'];
  const used = TEN.map(() => true);
  assert.equal(createHabitSlots(names, used).addState(), 'saveFirst');
  assert.equal(open(names).add(), 0); // acknowledged: free again
});

test('a saved habit has a history even when its slot is not marked as used', () => {
  const slots = createHabitSlots(TEN, TEN.map(() => false));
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
  const typed = ['', '  ', 'Yoga', 'Journal', 'No social media', 'Water', ' ', '', '', ''];
  assert.deepEqual(slots.namesToSave(typed),
    ['Read', 'Meditate', 'Yoga', 'Journal', 'No social media', 'Water', '', '', '', '']);
});

test('two habits removed and two added in one save all reach the message', () => {
  const slots = open(SEED_NAMES);
  slots.remove(0);
  slots.remove(3);
  slots.add();
  slots.add();
  const names = slots.namesToSave([...SEED_NAMES.slice(0, 6), 'Swim', 'Draw', '', '']);

  const values = Object.fromEntries(names.map((value, i) => [`Name[${i}]`, { value }]));
  const msg = toMessage(values, messageKeys, SEED_NAMES.map((name) => name !== ''));
  assert.deepEqual(names.slice(0, 8).map((_, i) => msg[messageKeys.Name + i]),
    ['', 'Meditate', 'Stretch', '', 'No social media', 'Water', 'Swim', 'Draw']);

  assert.deepEqual(shown(open(names)), [1, 2, 4, 5, 6, 7]); // reopened
});

test('page: Remove asks once more; a tap elsewhere takes the question back', () => {
  const env = fakePage(SEED_NAMES);
  env.tap('Remove0');
  assert.equal(env.items.Remove0.get(), 'Remove, with its history?');
  assert.equal(env.isHidden(0), false);
  env.tap('Heading3');
  assert.equal(env.items.Remove0.get(), 'Remove habit');
  env.tap('Remove0');
  env.tap('Remove0');
  assert.equal(env.isHidden(0), true);
});

test('page: the first tap on Remove says that all its days go', () => {
  const env = fakePage(['Read', '<b>x', '']);
  assert.deepEqual([env.removeNote(0), env.removeNote(1), env.removeNote(2)], ['', '', '']);
  env.tap('Remove0');
  assert.equal(env.removeNote(0),
    'Remove "Read"? All its days go, also those of earlier years. After Save this can\'t be undone.');
  assert.equal(env.removeNote(1), '');
  assert.deepEqual(env.scrolled, ['RemoveNote0']);
  env.tap('Heading1');
  assert.equal(env.removeNote(0), '');

  // As typed, not as HTML; and it follows the field.
  env.tap('Remove1');
  assert.match(env.removeNote(1), /^Remove "<b>x"\? /);
  env.type(1, 'Run');
  assert.match(env.removeNote(1), /^Remove "Run"\? /);
  env.tap('Remove1');
  assert.equal(env.isHidden(1), true);
  assert.equal(env.removeNote(1), '');
  assert.deepEqual(env.scrolled, ['RemoveNote0', 'RemoveNote1']);
});

test('page: a new habit, which has no days, gets no such line', () => {
  const env = fakePage(['Read', '']);
  env.tap('AddHabit');
  env.scrolled.length = 0;
  env.type(1, 'Run');
  env.tap('Remove1');
  assert.equal(env.items.Remove1.get(), 'Remove this new habit?');
  assert.equal(env.removeNote(1), '');
  assert.deepEqual(env.scrolled, []);
});

test('page: a section\'s heading follows the name as it is typed', () => {
  const env = fakePage(SEED_NAMES);
  assert.equal(env.heading(0), 'Read');
  env.type(0, 'Read more');
  assert.equal(env.heading(0), 'Read more');
});

test('page: submit writes the names to save into the fields before Clay reads them', () => {
  const env = fakePage(SEED_NAMES);
  env.tap('Remove0');
  env.tap('Remove0');
  env.items['Name[1]'].set('');
  env.tap('AddHabit');
  env.items['Name[6]'].set('Swim');
  assert.equal(env.items['Name[0]'].get(), 'Read'); // nothing changes until Save
  env.submit();
  assert.deepEqual(SEED_NAMES.map((_, i) => env.items[`Name[${i}]`].get()),
    ['', 'Meditate', 'Stretch', 'Journal', 'No social media', 'Water', 'Swim', '', '', '']);
});

test('page: a ninth and a tenth habit can be added, then Add gives way to a line', () => {
  const env = fakePage(TEN.map((name, i) => (i < 8 ? name : '')));
  assert.deepEqual([env.items.AddHabit.hidden, env.items.AddNote.hidden], [false, true]);
  env.tap('AddHabit');
  env.tap('AddHabit');
  assert.deepEqual([env.items.AddHabit.hidden, env.items.AddNote.hidden], [true, false]);
  assert.deepEqual([env.isHidden(8), env.isHidden(9)], [false, false]);
  assert.equal(env.items.AddNote.get(), 'Ten habits is the most.');
});

test('page: an escaped name shows and is saved as it was typed', () => {
  const names = ["a$'b", 'a$$b', '$$META$$', '</script>x', 'Read', '100%', '\u0001x', '\u000150%', ''];
  const env = fakePage(names.map(escapeName));
  assert.deepEqual(names.map((_, i) => env.items[`Name[${i}]`].get()), names);
  assert.equal(env.heading(0), "a$'b");
  env.submit();
  assert.deepEqual(names.map((_, i) => env.items[`Name[${i}]`].get()), names);
});

test('page: the backup\'s text is shown to read, and Copy copies all of it', () => {
  const env = fakePage(SEED_NAMES, 'Habitz backup 1\n100% $\' \u{1F3C3}');
  assert.equal(env.area().value, 'Habitz backup 1\n100% $\' \u{1F3C3}');
  assert.equal(env.area().readOnly, true);
  assert.equal(env.items.BackupNote.hidden, true);
  env.tap('CopyBackup');
  assert.deepEqual(env.copied, [env.area().value]);
  assert.deepEqual([env.items.BackupNote.hidden, env.items.BackupNote.get()], [false, 'Copied']);
});

test('page: what a backup lacks stands above Copy, a line each, and it isn\'t called whole', () => {
  const lines = ['Habit 3 can\'t be read.', '2 days can\'t be read.'];
  const env = fakePage(SEED_NAMES, 'text', undefined, { backupMissing: lines });
  const missing = env.items.BackupMissing;
  assert.equal(missing.hidden, false);
  assert.deepEqual(linesOf(missing), lines);
  assert.doesNotMatch(env.items.BackupAbout.get(), /\ball\b/i);
  assert.match(env.items.BackupAbout.get(), /Copy this text and keep it somewhere safe/);
  env.tap('CopyBackup');
  assert.deepEqual([env.copied, env.items.BackupNote.get()], [['text'], 'Copied']);
  assert.equal(missing.hidden, false);
});

test('page: a whole backup has no such lines, and its introduction stays', () => {
  const env = fakePage(SEED_NAMES, 'text');
  assert.equal(env.items.BackupMissing.hidden, true);
  assert.equal(env.items.BackupAbout.get(), 'About');
});

test('page: when it can\'t copy, it says how to', () => {
  for (const copy of [() => false, () => { throw new Error('not allowed'); }]) {
    const env = fakePage(SEED_NAMES, 'text', copy);
    env.tap('CopyBackup');
    assert.equal(env.items.BackupNote.get(), 'Hold the text to copy it.');
  }
});

test('page: without a backup it says so, and there is nothing to copy', () => {
  const env = fakePage(SEED_NAMES, '');
  for (const id of ['BackupAbout', 'BackupText', 'BackupMissing', 'CopyBackup']) assert.equal(env.items[id].hidden, true);
  assert.equal(env.items.BackupNote.hidden, false);
  assert.equal(env.items.BackupNote.get(),
    'The watch didn\'t send its habits. Close this page and open it again.');
  assert.equal(env.area(), undefined);
});

test('page: a text that isn\'t a backup is refused, with its line when it has one', () => {
  const env = fakePage(SEED_NAMES);
  assert.equal(env.items.RestoreNote.hidden, true);
  assert.equal(env.items.Restore.get(), 'Check backup');
  env.tap('Restore');
  assert.equal(env.restoreNote(), 'This isn\'t a Habitz backup. Paste a text from "Copy backup".');
  env.paste(textOf({}).replace('.2', '.3'));
  assert.equal(env.items.RestoreNote.hidden, true); // until it is checked
  env.tap('Restore');
  assert.equal(env.restoreNote(), 'Line 12: A day is 0, 1, 2, . or ?.\nCorrect it, or paste another backup.');
  assert.equal(env.items.Restore.get(), 'Check backup');
  env.paste(textOf({ habits: [] }));
  env.tap('Restore');
  assert.equal(env.restoreNote(), 'This backup has no habits. Paste another one.');
  env.tap('Restore');
  env.tap('Restore');
  assert.equal(env.location.href, 'page');
});

test('page: before a paste it says that a restore can\'t be undone, and to keep the current backup first', () => {
  const env = fakePage(SEED_NAMES, textOf({}));
  assert.equal(env.items.RestoreAbout.get(), aboutRestore());
  assert.match(aboutRestore(), /can't be undone, so first copy the current backup above, and keep it in a note/);
});

test('page: without a current backup it doesn\'t point at one', () => {
  const about = fakePage(SEED_NAMES, '').items.RestoreAbout.get();
  assert.equal(about, 'Paste the text of a backup here. It replaces every habit and day on the watch. ' +
    'This can\'t be undone.');
});

test('page: the second tap says that it can\'t be undone, below the button', () => {
  const env = fakePage(SEED_NAMES);
  const undone = () => (env.items.RestoreAskNote.hidden ? '' : env.items.RestoreAskNote.get());
  env.paste(textOf({}));
  env.tap('Restore');
  assert.equal(undone(), '');
  assert.deepEqual(env.scrolled, []);
  env.tap('Restore');
  assert.equal(undone(), 'This can\'t be undone.');
  assert.deepEqual(env.scrolled, ['RestoreAskNote']); // the page may end above it
  env.tap('AddHabit');
  assert.equal(undone(), '');
  env.tap('Restore');
  env.paste(textOf({}));
  assert.equal(undone(), '');
});

test('page: a backup is told, and replaces everything after a second tap', () => {
  const env = fakePage(SEED_NAMES);
  const text = textOf({ name: "100% $' é" });
  env.paste(text);
  env.tap('Restore');
  assert.equal(env.restoreNote(), 'Backup of 28 December 2026: 1 habit, 2 days done, the last on 18 December 2026.');
  assert.equal(env.items.Restore.get(), 'Replace everything on the watch');
  env.tap('Restore');
  assert.equal(env.items.Restore.get(), 'Replace all habits and days?');
  assert.equal(env.location.href, 'page');
  env.tap('Restore');
  const [, response] = env.location.href.match(/^back#(.*)$/);
  assert.deepEqual(JSON.parse(decodeURIComponent(response)), { Import: text });
});

test('page: a tap elsewhere takes the question back, and another text has to be checked again', () => {
  const env = fakePage(SEED_NAMES);
  env.paste(textOf({}));
  env.tap('Restore');
  env.tap('Restore');
  env.tap('AddHabit');
  assert.equal(env.items.Restore.get(), 'Replace everything on the watch');
  env.tap('Restore');
  env.paste('Habitz backup 1');
  assert.equal(env.items.Restore.get(), 'Check backup');
  env.tap('Restore');
  assert.equal(env.restoreNote(), 'This text isn\'t complete. Copy all of it.');
  assert.equal(env.location.href, 'page');
});

test('page: a backup can be put back when the watch didn\'t send its habits', () => {
  const env = fakePage(SEED_NAMES, '');
  env.paste(textOf({}));
  env.tap('Restore');
  assert.equal(env.items.Restore.get(), 'Replace everything on the watch');
});

test('page: while a backup is being restored there is only that message', () => {
  const env = fakePage(SEED_NAMES, '', undefined, { restoring: true });
  assert.equal(env.items.TopNote.get(), 'A backup is being restored. Close this page and open it again in a moment.');
  assert.deepEqual(env.form.map((element) => element.classes.has('hide')), [false, true, true]);
});

test('page: a restore that failed is told above the habits', () => {
  assert.equal(fakePage(SEED_NAMES).items.TopNote.hidden, true);
  const late = fakePage(SEED_NAMES, '', undefined, { restoreFailed: 'late' });
  assert.equal(late.items.TopNote.get(), 'The last restore didn\'t reach the watch. Nothing was changed. ' +
    'Paste the backup again to retry.');
  assert.equal(late.items.TopNote.hidden, false);
  const refused = fakePage(SEED_NAMES, '', undefined, { restoreFailed: 'refused' });
  assert.equal(refused.items.TopNote.get(), 'The last restore failed. Nothing was changed. ' +
    'Paste the backup again to retry.');
});

test('page: a pasted backup says what it lacks in the words above Copy', () => {
  for (const [fields, lines] of [
    [{ missing: [2] }, ['Habit 3 can\'t be read and isn\'t in this backup.']],
    [{ missing: [2, 5] }, ['Habits 3 and 6 can\'t be read and aren\'t in this backup.']],
    [{ marks: '?1' }, ['1 day can\'t be read and is empty in this backup.']],
    [{ marks: '?2?1' }, ['2 days can\'t be read and are empty in this backup.']],
    [{ unsaved: true }, ['The last changes couldn\'t be saved and may be missing from this backup.']],
    [{ marks: '?1', unsaved: true, missing: [2] }, [
      'Habit 3 can\'t be read and isn\'t in this backup.',
      '1 day can\'t be read and is empty in this backup.',
      'The last changes couldn\'t be saved and may be missing from this backup.'
    ]],
    [{}, []]
  ]) {
    const text = textOf(fields);
    const env = fakePage(SEED_NAMES, text, undefined, { backupMissing: missingLines(readBackup(text).backup) });
    env.paste(text);
    env.tap('Restore');
    const [summary, ...lacks] = env.restoreNote().split('\n');
    assert.match(summary, /^Backup of 28 December 2026: 1 habit, /);
    assert.deepEqual(lacks, lines);
    assert.deepEqual(linesOf(env.items.BackupMissing), lines);
    const gaps = (id) => env.items[id].$manipulatorTarget[0].children.map((line) => line.style.marginTop || '');
    assert.deepEqual(gaps('RestoreNote'), ['', ...lines.map(() => '.5rem')]);
    assert.deepEqual(gaps('BackupMissing'), lines.map((_, i) => (i > 0 ? '.5rem' : '')));
    assert.equal(env.items.Restore.get(), 'Replace everything on the watch');
  }
});

test('page: a pasted backup is told by what it lacks itself, not by what the watch\'s lacks', () => {
  const told = (watch, pasted) => {
    const env = fakePage(SEED_NAMES, watch, undefined, { backupMissing: missingLines(readBackup(watch).backup) });
    env.paste(pasted);
    env.tap('Restore');
    return env.restoreNote().split('\n').slice(1);
  };
  const lacking = textOf({ missing: [2] });
  assert.deepEqual(told(textOf({}), lacking), ['Habit 3 can\'t be read and isn\'t in this backup.']);
  assert.deepEqual(told(lacking, textOf({})), []);
});

test('what is in a backup: its habits and days, what it lacks, and days after today', () => {
  const told = (fields, today = 20805, lacks = []) => // 18 December
    describeBackup(readBackup(textOf(fields)).backup, lacks, today);
  assert.deepEqual(told({ marks: '0' }), ['Backup of 28 December 2026: 1 habit, no days done.']);
  assert.deepEqual(told({ marks: '1' }), ['Backup of 28 December 2026: 1 habit, 1 day done, the last on 18 December 2026.']);
  assert.deepEqual(told({ marks: '?2?1' }, 20804, ['No habit 3.', 'No 2 days.']), [
    'Backup of 28 December 2026: 1 habit, 2 days done, the last on 18 December 2026.',
    'No habit 3.',
    'No 2 days.',
    'It has days after today.'
  ]);
});

test('the sources copied into the page survive Clay\'s String.replace', () => {
  for (const fn of [page.habitsPage, page.createHabitSlots, page.describeBackup, readBackup, missingLines]) {
    assert.doesNotMatch(fn.toString(), /\$[$&`'"]/);
  }
});

// The page opened on names the watch has too.
function open(names) {
  return createHabitSlots(names, names.map((name) => name !== ''));
}

// A backup of one habit, unless `habits` says otherwise, whose last day is 18 December 2026.
function textOf({ name = 'Read', marks = '2001', unsaved = false, missing = [], habits }) {
  const first = 20805 - marks.length + 1;
  const habit = { slot: 0, name, color: 'purple', maxLevel: 2, start: first, first, marks,
    window: 20805 - 364, carry: 0, best: 0 };
  return writeBackup({ made: '2026-12-28 09:14', header: 'dots', weekStart: 0, listDays: 0, habits: habits || [habit], missing, unsaved });
}

// habitsPage run from its source on stand-ins for Clay's items and the document. tap() calls the
// document's capture handlers, then the item's own. copied: what the page copied, unless copy() says
// that it can't; area(): the backup's text field; paste(text) fills the one to put a backup back. location is
// the window's. userData: what else the phone gave the page, such as backupMissing.
function fakePage(names, backup = '', copy = () => true, userData = {}) {
  const items = {};
  const scrolled = [];
  const copied = [];
  let selected = null;
  const documentHandlers = { click: [], submit: [] };
  const sections = names.map(() => fakeElement());
  names.forEach((name, i) => {
    items[`Heading${i}`] = fakeItem('', sections[i]);
    items[`Name[${i}]`] = fakeItem(name, sections[i]);
    items[`Remove${i}`] = fakeItem('', sections[i]);
    items[`RemoveNote${i}`] = fakeItem('', sections[i]);
    items[`RemoveNote${i}`].$element[0].scrollIntoView = () => scrolled.push(`RemoveNote${i}`);
  });
  items.AddHabit = fakeItem('Add habit');
  items.AddNote = fakeItem('');
  for (const id of ['BackupAbout', 'BackupText', 'BackupMissing', 'CopyBackup', 'BackupNote']) {
    items[id] = fakeItem(id === 'BackupAbout' ? 'About' : '', { parentNode: { style: {} } });
  }
  const restoreSection = { style: {} };
  for (const id of ['RestoreAbout', 'RestoreText', 'RestoreNote', 'Restore', 'RestoreAskNote']) {
    items[id] = fakeItem(defaultOf(id), { parentNode: restoreSection });
  }
  items.RestoreAskNote.$element[0].scrollIntoView = () => scrolled.push('RestoreAskNote');
  const form = [];
  items.TopNote = fakeItem('', { children: form });
  form.push(items.TopNote.$element[0], fakeElement(), fakeElement());
  const window = { returnTo: 'back#', location: { href: 'page' } };
  const document = {
    createElement(tag) {
      assert.ok(['textarea', 'div'].includes(tag));
      const area = Object.assign(fakeElement(), { value: '' });
      area.setSelectionRange = (from, to) => { selected = area.value.slice(from, to); };
      return area;
    },
    execCommand(command) {
      assert.equal(command, 'copy');
      return copy() && copied.push(selected) > 0;
    },
    addEventListener(type, handler, capture) {
      assert.equal(capture, true);
      documentHandlers[type].push(handler);
    }
  };
  const clayConfig = {
    EVENTS: { AFTER_BUILD: 'AFTER_BUILD' },
    meta: { userData: { createHabitSlots, usedSlots: names.map((name) => name !== ''),
      backup: encodeURIComponent(backup), backupMissing: [], readBackup, missingLines, describeBackup,
      restoring: false, restoreFailed: '', ...userData } },
    getItemById: (id) => items[id],
    getItemByMessageKey: (key) => items[key],
    on: (event, handler) => handler()
  };
  new Function('document', 'window', `return ${page.habitsPage.toString()}`)(document, window).call(clayConfig);
  return {
    items,
    scrolled,
    copied,
    form,
    location: window.location,
    area: () => items.BackupText.$element[0].children[0],
    paste(text) {
      const area = items.RestoreText.$element[0].children[0];
      area.value = text;
      area.listeners.input();
    },
    // The lines under the pasted text, '' when they are hidden.
    restoreNote: () => (items.RestoreNote.hidden ? '' : linesOf(items.RestoreNote).join('\n')),
    tap(id) {
      documentHandlers.click.forEach((handler) => handler({ target: items[id].$element[0] }));
      items[id].handlers.forEach((handler) => handler());
    },
    submit: () => documentHandlers.submit.forEach((handler) => handler()),
    type(i, name) {
      items[`Name[${i}]`].set(name);
      items[`Name[${i}]`].$manipulatorTarget[0].listeners.input();
    },
    heading: (i) => items[`Heading${i}`].$manipulatorTarget[0].textContent,
    // What the line below Remove shows, '' when it is hidden.
    removeNote: (i) => {
      const note = items[`RemoveNote${i}`];
      return note.hidden ? '' : note.$manipulatorTarget[0].textContent;
    },
    isHidden: (i) => sections[i].classes.has('hide')
  };
}

function aboutRestore() {
  return defaultOf('RestoreAbout');
}

// What clay-config.js gives an item to start with.
function defaultOf(id) {
  const items = buildConfig(SEED, PALETTE).flatMap((part) => part.items || [part]);
  return items.find((item) => item.id === id).defaultValue;
}

// The lines that the page's showLines put in an item.
function linesOf(item) {
  return item.$manipulatorTarget[0].children.map((line) => line.textContent);
}

function fakeItem(value, parentNode) {
  const element = fakeElement(parentNode);
  const item = {
    hidden: false,
    handlers: [],
    $element: [element],
    $manipulatorTarget: [element],
    get: () => value,
    set: (v) => { value = v; },
    on: (event, handler) => item.handlers.push(handler),
    hide: () => { item.hidden = true; },
    show: () => { item.hidden = false; }
  };
  return item;
}

function fakeElement(parentNode) {
  const classes = new Set();
  let text = '';
  const element = {
    get textContent() { return text; },
    set textContent(value) { // takes the children away, as the browser does
      text = value;
      element.children.length = 0;
    },
    parentNode,
    style: {},
    classes,
    children: [],
    appendChild: (child) => element.children.push(child),
    listeners: {},
    classList: { toggle: (name, on) => (on ? classes.add(name) : classes.delete(name)) },
    contains: (other) => other === element,
    addEventListener: (type, handler) => { element.listeners[type] = handler; },
    focus() {},
    scrollIntoView() {}
  };
  return element;
}

function shown(slots) {
  return TEN.map((_, i) => i).filter(slots.isShown);
}
