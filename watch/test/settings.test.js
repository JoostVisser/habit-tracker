// Settings page and sender (src/pkjs/settings.js, clay-config.js).
const test = require('node:test');
const assert = require('node:assert/strict');
const { readFileSync } = require('node:fs');
const {
  PALETTE, SEED, PENDING_KEY, toMessage, messageFromResponse, sentNames, usedSlots, keepUsedSlots, oddNames, escapeName,
  createSender
} = require('../src/pkjs/settings');
const { buildConfig } = require('../src/pkjs/clay-config');

const KEYS = require('../package.json').pebble.messageKeys;
const OLD_NAME = 10000; // the numbers of earlier builds, now retired
const OLD_FORMAT = 10024;
const ALL_USED = SEED.map(() => true);

test('toMessage on the Clay defaults gives the seed slots and Format 1', () => {
  const msg = toMessage(clayDefaults(buildConfig(SEED, PALETTE)), KEYS, ALL_USED);
  const range = (from) => Array.from({ length: 10 }, (_, i) => msg[from + i]);
  assert.deepEqual(range(10100), ['Read', 'Meditate', 'Stretch', 'Journal', 'No social media', 'Water', '', '', '', '']);
  assert.deepEqual(range(10116), ['purple', 'teal', 'orange', 'blue', 'pink', 'yellow', 'red', 'green', 'purple', 'teal']);
  assert.deepEqual(range(10132), [2, 2, 2, 2, 1, 1, 1, 1, 1, 1]);
  assert.equal(msg[10148], 1);
  assert.equal(msg[10149], 0); // the page without a stored Header shows Dots
  assert.equal(msg[10158], 0); // nor Week starts on: Monday
  assert.equal(msg[10159], 0); // and Last 7 days
  assert.equal(msg[10160], 0); // and Auto
  assert.equal(Object.keys(msg).length, 35);
});

test('Header is sent as 0 or 1, and left out when the page has no value', () => {
  const header = (value) => toMessage({ Header: { value } }, KEYS, ALL_USED)[10149];
  assert.deepEqual(['0', '1', 0, 1].map(header), [0, 1, 0, 1]);
  assert.deepEqual(['2', '', null, undefined, 'none'].map(header), Array(5).fill(undefined));
  assert.ok(!(10149 in toMessage({}, KEYS, ALL_USED)));
});

test('the week start is sent as 0, 5 or 6, and left out when the page has no value', () => {
  const start = (value) => toMessage({ WeekStart: { value } }, KEYS, ALL_USED)[10158];
  assert.deepEqual(['0', '5', '6', 5].map(start), [0, 5, 6, 5]);
  assert.deepEqual(['1', '7', '-1', '', null, undefined, 'Sunday'].map(start), Array(7).fill(undefined));
  assert.ok(!(10158 in toMessage({}, KEYS, ALL_USED)));
});

test('the list\'s days are sent as 0 or 1, and left out when the page has no value', () => {
  const days = (value) => toMessage({ ListDays: { value } }, KEYS, ALL_USED)[10159];
  assert.deepEqual(['0', '1', 0, 1].map(days), [0, 1, 0, 1]);
  assert.deepEqual(['2', '-1', '', null, undefined, 'This week'].map(days), Array(6).fill(undefined));
  assert.ok(!(10159 in toMessage({}, KEYS, ALL_USED)));
});

test('the text size is sent as 0 to 3, and left out when the page has no value', () => {
  const size = (value) => toMessage({ TextSize: { value } }, KEYS, ALL_USED)[10160];
  assert.deepEqual(['0', '1', '2', '3', 3].map(size), [0, 1, 2, 3, 3]);
  assert.deepEqual(['4', '-1', '', null, undefined, 'Larger'].map(size), Array(6).fill(undefined));
  assert.ok(!(10160 in toMessage({}, KEYS, ALL_USED)));
});

test('an empty slot is sent only when the watch may hold a habit there', () => {
  const values = Object.fromEntries(SEED.map((_, i) => [`Name[${i}]`, { value: '' }]));
  const used = SEED.map((_, i) => i === 2 || i === 9);
  const msg = toMessage(values, KEYS, used);
  assert.deepEqual(Object.keys(msg), ['10102', '10109', '10118', '10125', '10134', '10141', '10148']);
  assert.deepEqual([msg[10102], msg[10109]], ['', '']);
});

test('the largest message is 866 bytes, within the watch\'s inbox', () => {
  const values = { Header: { value: '1' }, WeekStart: { value: '6' }, ListDays: { value: '1' },
    TextSize: { value: '3' } };
  SEED.forEach((_, i) => {
    values[`Name[${i}]`] = { value: 'é'.repeat(24) };
    values[`Color[${i}]`] = { value: 'yellow' };
    values[`MaxLevel[${i}]`] = { value: '2' };
  });
  const msg = toMessage(values, KEYS, ALL_USED);
  assert.equal(Object.keys(msg).length, 35);
  const bytes = 1 + Object.values(msg).reduce((sum, value) =>
    sum + 7 + (typeof value === 'string' ? Buffer.byteLength(value) + 1 : 4), 0);
  assert.equal(bytes, 866);
  const main = readFileSync(`${__dirname}/../src/c/main.c`, 'utf8');
  assert.ok(bytes <= Number(main.match(/#define INBOX_BYTES (\d+)/)[1]));
});

test('names are trimmed and cut to 24 characters', () => {
  const name = (value) => toMessage({ 'Name[0]': { value } }, KEYS, ALL_USED)[10100];
  assert.equal(name('  Read  '), 'Read');
  assert.equal(name('   '), '');
  assert.equal(name('abcdefghijklmnopqrstuvwxyz1234'), 'abcdefghijklmnopqrstuvwx');
  assert.equal(name('Crème brûlée'), 'Crème brûlée');
  assert.equal(name('ééééééééééééééééééééééééé').length, 24);
});

test('half an emoji is dropped from a name, and never empties a slot', () => {
  const name = (value) => toMessage({ 'Name[0]': { value } }, KEYS, ALL_USED)[10100];
  assert.equal(name('Run \ud83d'), 'Run');
  assert.equal(name('\udc4dR\ud83dun 👍'), 'Run 👍');
  assert.equal(name('\ud83d' + 'a'.repeat(24)), 'a'.repeat(24)); // it doesn't count
  assert.equal(name('\ud83d'), undefined); // "" would delete the habit
});

test('a slot without a name is left out whole, so the watch keeps it', () => {
  const msg = toMessage({ 'Color[3]': { value: 'red' }, 'MaxLevel[3]': { value: '2' } }, KEYS, ALL_USED);
  assert.ok(!(10103 in msg) && !(10119 in msg) && !(10135 in msg));
  assert.deepEqual(Object.keys(msg), ['10148']);
});

test('names are also cut to 48 UTF-8 bytes at a character boundary', () => {
  const name = (value) => toMessage({ 'Name[0]': { value } }, KEYS, ALL_USED)[10100];
  assert.equal(name('水'.repeat(20)), '水'.repeat(16)); // 3 bytes each: 16 fit in 48
  assert.equal(name('é'.repeat(24)), 'é'.repeat(24)); // 2 bytes each: exactly 48
  assert.equal(name('a' + '水'.repeat(16)), 'a' + '水'.repeat(15)); // 49 bytes → drop the last
  assert.equal(name('😀'.repeat(13)), '😀'.repeat(12)); // 4 bytes each
});

test('steps "2" and "1" pass, anything else is 1; an unknown colour is the slot default', () => {
  const named = Object.fromEntries(SEED.map((_, i) => [`Name[${i}]`, { value: 'x' }]));
  const msg = toMessage(
    {
      ...named,
      'MaxLevel[0]': { value: '2' },
      'MaxLevel[1]': { value: '1' },
      'MaxLevel[2]': { value: '3' },
      'MaxLevel[4]': { value: 2 },
      'Color[0]': { value: 'magenta' },
      'Color[6]': { value: '' },
      'Color[1]': { value: 'pink' }
    },
    KEYS,
    ALL_USED
  );
  assert.deepEqual([msg[10132], msg[10133], msg[10134], msg[10135], msg[10136]], [2, 1, 1, 1, 2]);
  assert.deepEqual([msg[10116], msg[10122], msg[10117]], ['purple', 'red', 'pink']);
});

test('buildConfig: a line on top, ten habit sections with name, colour, steps, Remove and their lines, then Add, the help, Header, text size and its line, week start, list and its example, Backup, Saved backups and Restore, Save', () => {
  const [top, ...config] = buildConfig(SEED, PALETTE);
  assert.deepEqual([top.type, top.id], ['text', 'TopNote']);
  const sections = config.slice(0, 10);
  assert.ok(sections.every((item) => item.type === 'section'));
  sections.forEach((section, i) => {
    const [heading, name, nameNote, color, steps, stepsNote, remove, removeNote] = section.items;
    assert.equal(heading.id, `Heading${i}`);
    assert.deepEqual([remove.type, remove.id], ['button', `Remove${i}`]);
    assert.deepEqual([removeNote.type, removeNote.id], ['text', `RemoveNote${i}`]);
    assert.deepEqual([name.type, name.messageKey, name.attributes.maxlength, name.defaultValue],
      ['input', `Name[${i}]`, 24, SEED[i].name]);
    assert.deepEqual([name.attributes.autocomplete, name.attributes.enterkeyhint], ['off', 'done']);
    assert.deepEqual([nameNote.id, nameNote.defaultValue], [`NameNote${i}`, 'Short names fit best on the watch.']);
    assert.equal(stepsNote.id, `StepsNote${i}`);
    assert.deepEqual([color.type, color.messageKey, color.defaultValue], ['radiogroup', `Color[${i}]`, SEED[i].color]);
    assert.deepEqual(color.options.map((o) => o.value), PALETTE);
    assert.equal(words(color.options[0].label), 'Red');
    assert.deepEqual([steps.type, steps.messageKey], ['radiogroup', `MaxLevel[${i}]`]);
    assert.equal(steps.label, 'A day can be');
    assert.deepEqual(steps.options.map((o) => [words(o.label), o.value]), [['Done', '1'], ['Half or fully done', '2']]);
  });
  const submits = config.filter((item) => item.type === 'submit');
  assert.deepEqual(submits, [{ type: 'submit', id: 'Save', defaultValue: 'Save' }]);
  assert.deepEqual(config.slice(10).map((item) => item.id || item.type),
    ['AddHabit', 'AddNote', 'section', 'WatchHeading', 'section', 'BackupsHeading', 'section', 'section', 'section', 'Save']);
  const backup = config[16].items;
  assert.deepEqual(backup.map((item) => item.id),
    ['BackupHeading', 'BackupAbout', 'BackupUnsaved', 'BackupText', 'BackupMissing', 'CopyBackup', 'BackupNote']);
  const saved = config[17].items;
  assert.deepEqual(saved.map((item) => item.id), ['SavedHeading', 'SavedAbout', 'NotSaved',
    ...[0, 1].flatMap((i) => [`SavedCopy${i}`, `CopySaved${i}`, `RestoreSaved${i}`, `SavedNote${i}`]), 'SavedText']);
  const restore = config[18].items;
  assert.deepEqual(restore.map((item) => item.id),
    ['RestoreHeading', 'RestoreAbout', 'RestoreText', 'RestoreNote', 'RestoreUnsaved', 'Restore', 'RestoreAskNote']);
  assert.ok(backup.concat(saved, restore).every((item) => !('messageKey' in item))); // or Clay sends and stores it
  const [header, textSize, textSizeNote, weekStart, listDays, ...more] = config[14].items;
  assert.deepEqual(more, [{ type: 'text', id: 'WeekStrip', defaultValue: '' },
    { type: 'text', id: 'WeekStripNote', defaultValue: 'Example, on a Tuesday' }]);
  assert.deepEqual(config[12].items.map((item) => [item.type, item.id]), [['heading', 'HelpHeading'], ['text', 'HelpText']]);
  assert.deepEqual([header.type, header.messageKey, header.label, header.defaultValue],
    ['radiogroup', 'Header', 'Header', '0']);
  assert.deepEqual(header.options, [
    { label: 'Dots', value: '0' },
    { label: 'None', value: '1' }
  ]);
  assert.deepEqual([textSize.type, textSize.messageKey, textSize.label, textSize.defaultValue],
    ['radiogroup', 'TextSize', 'Text size', '0']);
  assert.deepEqual(textSize.options, [
    { label: 'Auto', value: '0' },
    { label: 'Smaller', value: '1' },
    { label: 'Regular', value: '2' },
    { label: 'Larger', value: '3' }
  ]);
  assert.deepEqual(textSizeNote, { type: 'text', id: 'TextSizeNote', defaultValue: '' });
  assert.deepEqual([weekStart.type, weekStart.messageKey, weekStart.label, weekStart.defaultValue],
    ['radiogroup', 'WeekStart', 'Week starts on', '0']);
  assert.deepEqual(weekStart.options, [
    { label: 'Monday', value: '0' },
    { label: 'Saturday', value: '5' },
    { label: 'Sunday', value: '6' }
  ]);
  assert.deepEqual([listDays.type, listDays.messageKey, listDays.label, listDays.defaultValue],
    ['radiogroup', 'ListDays', 'Days in the list', '0']);
  assert.deepEqual(listDays.options, [
    { label: 'Last 7 days', value: '0' },
    { label: 'This week', value: '1' }
  ]);
});

test('sender: two failures then success is 3 sends 1000 ms apart, nothing pending', () => {
  const env = fakeEnv([false, false, true]);
  env.sender.save({ 10148: 1 });
  env.run();
  assert.deepEqual(env.sentAt, [0, 1000, 2000]);
  assert.equal(env.storage.getItem(PENDING_KEY), null);
});

test('sender: three failures keep the message pending; resendPending sends and clears it', () => {
  const env = fakeEnv([false, false, false, true]);
  env.sender.save({ 10100: 'Read', 10148: 1 });
  env.run();
  assert.equal(env.sentAt.length, 3);
  assert.deepEqual(JSON.parse(env.storage.getItem(PENDING_KEY)), { 10100: 'Read', 10148: 1 });

  env.sender.resendPending();
  env.run();
  assert.equal(env.sentAt.length, 4);
  assert.deepEqual(env.sent[3], { 10100: 'Read', 10148: 1 });
  assert.equal(env.storage.getItem(PENDING_KEY), null);
});

test('sender: a save the eight-slot page left pending is sent as it was', () => {
  const old = { 10148: 1 };
  for (let i = 0; i < 8; i++) Object.assign(old, { [10100 + i]: i ? '' : 'Read', [10116 + i]: 'red', [10132 + i]: 1 });
  const env = fakeEnv([true]);
  env.storage.setItem(PENDING_KEY, JSON.stringify(old));
  env.storage.setItem('habitz-used-slots', JSON.stringify(Array(8).fill(true)));
  env.sender.resendPending();
  assert.deepEqual(env.sent, [old]);
  assert.equal(env.storage.getItem(PENDING_KEY), null);
  assert.deepEqual(usedSlots(env.storage), [true, ...Array(9).fill(false)]);
});

test('a page closed without saving gives no message, so nothing is sent', () => {
  const getSettings = () => assert.fail('getSettings called');
  assert.equal(messageFromResponse('', getSettings, KEYS, ALL_USED), null);
  assert.equal(messageFromResponse(undefined, getSettings, KEYS, ALL_USED), null);
  const saved = messageFromResponse('{}', () => ({ 'Name[0]': { value: 'Read' } }), KEYS, ALL_USED);
  assert.equal(saved[10100], 'Read');
});

test('sender: a late failure of an older save does not replace a newer one', () => {
  const env = fakeEnv([false, true, false, false]);
  env.sender.save({ 10100: 'A', 10148: 1 }); // fails at 0, retries at 1000 and 2000
  env.sender.save({ 10100: 'B', 10148: 1 }); // acknowledged at once
  env.run();
  assert.equal(env.storage.getItem(PENDING_KEY), null);
});

test('sender: a newer save cancels the retries of an older one', () => {
  const env = fakeEnv([false, true, true]); // A's retry would succeed if it were sent
  env.sender.save({ 10100: 'A', 10148: 1 });
  env.sender.save({ 10100: 'B', 10148: 1 });
  env.run();
  assert.deepEqual(env.sent.map((m) => m[10100]), ['A', 'B']);
  assert.equal(env.storage.getItem(PENDING_KEY), null);
});

test('sender: a save is kept when the app stops during its retries', () => {
  const env = fakeEnv([false, true]);
  env.storage.setItem(PENDING_KEY, JSON.stringify({ 10100: 'A', 10148: 1 }));
  env.sender.save({ 10100: 'B', 10148: 1 }); // nacked once; the app stops, so no retry runs

  env.newSender().resendPending();
  assert.deepEqual(env.sent.map((m) => m[10100]), ['B', 'B']);
  assert.equal(env.storage.getItem(PENDING_KEY), null);
});

test('sender: a late ack of an older save keeps the newer one pending', () => {
  const env = fakeEnv([]);
  const acks = [];
  const sender = createSender({ send: (msg, onAck) => acks.push(onAck), schedule: () => {}, storage: env.storage, keys: KEYS });
  sender.save({ 10100: 'A', 10148: 1 });
  sender.save({ 10100: 'B', 10148: 1 });

  acks[0]({});
  assert.equal(JSON.parse(env.storage.getItem(PENDING_KEY))[10100], 'B');
  acks[1]({});
  assert.equal(env.storage.getItem(PENDING_KEY), null);
});

test('sender: a save left waiting by a build with the old key numbers is sent once, then dropped', () => {
  const env = fakeEnv([true]);
  const old = { [OLD_NAME]: 'Swim', [OLD_FORMAT]: 1 };
  env.storage.setItem(PENDING_KEY, JSON.stringify(old));
  const used = usedSlots(env.storage);

  env.sender.resendPending(); // the watch acknowledges it, then ignores it: no Format it knows
  assert.deepEqual(env.sent, [old]);
  assert.ok(!(KEYS.Format in env.sent[0]));
  assert.equal(env.storage.getItem(PENDING_KEY), null);
  assert.deepEqual(usedSlots(env.storage), used);

  env.newSender().resendPending();
  assert.equal(env.sent.length, 1);
});

test('sender: an empty message or nothing pending sends nothing', () => {
  const env = fakeEnv([]);
  env.sender.save(undefined);
  env.sender.save({});
  env.sender.resendPending();
  env.run();
  assert.equal(env.sent.length, 0);
});

test('sentNames gives the names as the watch gets them, for the page to show', () => {
  const msg = toMessage({ 'Name[0]': { value: ' Read ' }, 'Name[2]': { value: '水'.repeat(20) }, 'Name[9]': { value: 'Draw ' } },
    KEYS, ALL_USED);
  assert.deepEqual(sentNames(msg, KEYS),
    { 'Name[0]': 'Read', 'Name[2]': '水'.repeat(16), 'Name[9]': 'Draw' });
});

test('usedSlots: the seed habits before any save, also when the stored value is damaged', () => {
  const env = fakeEnv([]);
  const seed = [true, true, true, true, true, true, false, false, false, false];
  assert.deepEqual(usedSlots(env.storage), seed);
  env.storage.setItem('habitz-used-slots', '{oops');
  assert.deepEqual(usedSlots(env.storage), seed);
});

test('usedSlots: a list of eight, from an older page, leaves slots 9 and 10 free', () => {
  const env = fakeEnv([]);
  env.storage.setItem('habitz-used-slots', JSON.stringify(Array(8).fill(true)));
  assert.deepEqual(usedSlots(env.storage), [...Array(8).fill(true), false, false]);
});

test('keepUsedSlots: a habit the page has stored counts as used, whatever the record says', () => {
  const env = fakeEnv([]);
  env.storage.setItem('habitz-used-slots', JSON.stringify(Array(8).fill(true))); // an older build's
  env.storage.setItem('clay-settings', '{"Name[8]":"Draw","Name[9]":""}');
  keepUsedSlots(env.storage);
  assert.deepEqual(usedSlots(env.storage).slice(8), [true, false]); // so removing Draw is sent
});

test('usedSlots: slots 9 and 10 are tracked like the others', () => {
  const env = fakeEnv([true, true]);
  env.sender.save({ 10108: 'Floss', 10109: 'Draw', 10148: 1 });
  assert.deepEqual(usedSlots(env.storage).slice(8), [true, true]);
  env.sender.save({ 10108: '', 10148: 1 });
  assert.deepEqual(usedSlots(env.storage).slice(8), [false, true]);
});

test('usedSlots: a habit the page has stored counts as used until an ack, also without a record', () => {
  const env = fakeEnv([false, false, false, true]);
  env.storage.setItem('clay-settings', '{"Name[6]":"Swim"}');
  keepUsedSlots(env.storage);
  env.sender.save({ 10106: '', 10148: 1 });
  env.run();
  assert.equal(usedSlots(env.storage)[6], true); // Swim may still be on the watch
  assert.deepEqual(usedSlots(env.storage).slice(7), [false, false, false]); // never named
  env.sender.resendPending();
  assert.equal(usedSlots(env.storage)[6], false);
});

test('usedSlots: an emptied slot stays used until the watch acknowledges it', () => {
  const env = fakeEnv([false, false, false, true]);
  env.sender.save({ 10100: '', 10148: 1 });
  env.run();
  assert.equal(usedSlots(env.storage)[0], true);

  env.sender.resendPending();
  assert.equal(usedSlots(env.storage)[0], false);
  assert.equal(usedSlots(env.storage)[1], true); // not in the message: unchanged
});

test('usedSlots: a named slot is used from the first send, since its ack can get lost', () => {
  const env = fakeEnv([false, false, false]);
  env.sender.save({ 10106: 'Swim', 10148: 1 });
  env.run();
  env.sender.save({ 10106: '', 10148: 1 });
  assert.equal(usedSlots(env.storage)[6], true);
});

test('oddNames: the stored names that would break Clay\'s page', () => {
  const env = fakeEnv([]);
  assert.deepEqual(oddNames(env.storage), {});
  env.storage.setItem('clay-settings', '{oops');
  assert.deepEqual(oddNames(env.storage), {});
  env.storage.setItem('clay-settings', JSON.stringify(
    { 'Name[0]': 'Read', 'Name[1]': "a$'b", 'Name[2]': '100%', 'Name[8]': '\u0001x', 'Name[9]': '<3', 'Color[0]': '$', Header: '1' }));
  assert.deepEqual(oddNames(env.storage), { 'Name[1]': "a$'b", 'Name[8]': '\u0001x', 'Name[9]': '<3' });
});

test('escapeName leaves no $ or <, and other names alone', () => {
  for (const name of ['Read', '100%', 'Crème & "x"', '']) assert.equal(escapeName(name), name);
  assert.equal(escapeName('$100% <'), '\u0001%24100%25 %3C');
  assert.equal(escapeName('\u000150%'), '\u0001\u000150%25'); // the page would undo it otherwise
  assert.equal(escapeName('$\ud83d'), '\u0001%24\ud83d'); // half an emoji doesn't throw
});

// A label without its circles or the rest of its HTML.
function words(label) {
  return label.replace(/<[^>]*>/g, '');
}

// The response Clay gives when the page is saved untouched: each item's default.
function clayDefaults(config) {
  const values = {};
  for (const section of config.filter((item) => item.type === 'section')) {
    for (const item of section.items) {
      if (item.messageKey) values[item.messageKey] = { value: item.defaultValue };
    }
  }
  return values;
}

// A fake clock, send and localStorage. results[k] says whether send k is acknowledged.
function fakeEnv(results) {
  let now = 0;
  const timers = [];
  const store = new Map();
  const env = {
    sent: [],
    sentAt: [],
    storage: {
      getItem: (k) => (store.has(k) ? store.get(k) : null),
      setItem: (k, v) => store.set(k, String(v)),
      removeItem: (k) => store.delete(k)
    },
    run() {
      while (timers.length) {
        timers.sort((a, b) => a.at - b.at);
        const timer = timers.shift();
        now = timer.at;
        timer.fn();
      }
    }
  };
  env.newSender = () => createSender({
    send(msg, onAck, onNack) {
      const ok = results[env.sent.length];
      env.sent.push(msg);
      env.sentAt.push(now);
      (ok ? onAck : onNack)({});
    },
    schedule: (fn, ms) => timers.push({ at: now + ms, fn }),
    storage: env.storage,
    keys: KEYS
  });
  env.sender = env.newSender();
  return env;
}
