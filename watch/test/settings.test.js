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
const ALL_USED = SEED.map(() => true);

test('toMessage on the Clay defaults gives the seed slots and Format 1', () => {
  const msg = toMessage(clayDefaults(buildConfig(SEED, PALETTE)), KEYS, ALL_USED);
  const range = (from) => Array.from({ length: 8 }, (_, i) => msg[from + i]);
  assert.deepEqual(range(10000), ['Read', 'Meditate', 'Stretch', 'Journal', 'No social media', 'Water', '', '']);
  assert.deepEqual(range(10008), ['purple', 'teal', 'orange', 'blue', 'pink', 'yellow', 'red', 'green']);
  assert.deepEqual(range(10016), [2, 2, 2, 2, 1, 1, 1, 1]);
  assert.deepEqual([msg[10027], msg[10028], msg[10029], msg[10030], msg[10031], msg[10032]],
    ['', '', 'purple', 'teal', 1, 1]); // slots 9 and 10
  assert.equal(msg[10024], 1);
  assert.equal(msg[10033], 0); // the page without a stored Header shows Dots
  assert.ok(!(10025 in msg) && !(10026 in msg));
  assert.equal(Object.keys(msg).length, 32);
});

test('Header is sent as 0 or 1, and left out when the page has no value', () => {
  const header = (value) => toMessage({ Header: { value } }, KEYS, ALL_USED)[10033];
  assert.deepEqual(['0', '1', 0, 1].map(header), [0, 1, 0, 1]);
  assert.deepEqual(['2', '', null, undefined, 'date'].map(header), Array(5).fill(undefined));
  assert.ok(!(10033 in toMessage({}, KEYS, ALL_USED)));
});

test('an empty slot is sent only when the watch may hold a habit there', () => {
  const values = Object.fromEntries(SEED.map((_, i) => [`Name[${i}]`, { value: '' }]));
  const used = SEED.map((_, i) => i === 2 || i === 9);
  const msg = toMessage(values, KEYS, used);
  assert.deepEqual(Object.keys(msg), ['10002', '10010', '10018', '10024', '10028', '10030', '10032']);
  assert.deepEqual([msg[10002], msg[10028]], ['', '']);
});

test('the largest message is 833 bytes, within the watch\'s inbox', () => {
  const values = { Header: { value: '1' } };
  SEED.forEach((_, i) => {
    values[`Name[${i}]`] = { value: 'é'.repeat(24) };
    values[`Color[${i}]`] = { value: 'yellow' };
    values[`MaxLevel[${i}]`] = { value: '2' };
  });
  const msg = toMessage(values, KEYS, ALL_USED);
  assert.equal(Object.keys(msg).length, 32);
  const bytes = 1 + Object.values(msg).reduce((sum, value) =>
    sum + 7 + (typeof value === 'string' ? Buffer.byteLength(value) + 1 : 4), 0);
  assert.equal(bytes, 833);
  const main = readFileSync(`${__dirname}/../src/c/main.c`, 'utf8');
  assert.ok(bytes <= Number(main.match(/#define INBOX_BYTES (\d+)/)[1]));
});

test('names are trimmed and cut to 24 characters', () => {
  const name = (value) => toMessage({ 'Name[0]': { value } }, KEYS, ALL_USED)[10000];
  assert.equal(name('  Read  '), 'Read');
  assert.equal(name('   '), '');
  assert.equal(name('abcdefghijklmnopqrstuvwxyz1234'), 'abcdefghijklmnopqrstuvwx');
  assert.equal(name('Crème brûlée'), 'Crème brûlée');
  assert.equal(name('ééééééééééééééééééééééééé').length, 24);
});

test('half an emoji is dropped from a name, and never empties a slot', () => {
  const name = (value) => toMessage({ 'Name[0]': { value } }, KEYS, ALL_USED)[10000];
  assert.equal(name('Run \ud83d'), 'Run');
  assert.equal(name('\udc4dR\ud83dun 👍'), 'Run 👍');
  assert.equal(name('\ud83d' + 'a'.repeat(24)), 'a'.repeat(24)); // it doesn't count
  assert.equal(name('\ud83d'), undefined); // "" would delete the habit
});

test('a slot without a name is left out whole, so the watch keeps it', () => {
  const msg = toMessage({ 'Color[3]': { value: 'red' }, 'MaxLevel[3]': { value: '2' } }, KEYS, ALL_USED);
  assert.ok(!(10003 in msg) && !(10011 in msg) && !(10019 in msg));
  assert.deepEqual(Object.keys(msg), ['10024']);
});

test('names are also cut to 48 UTF-8 bytes at a character boundary', () => {
  const name = (value) => toMessage({ 'Name[0]': { value } }, KEYS, ALL_USED)[10000];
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
  assert.deepEqual([msg[10016], msg[10017], msg[10018], msg[10019], msg[10020]], [2, 1, 1, 1, 2]);
  assert.deepEqual([msg[10008], msg[10014], msg[10009]], ['purple', 'red', 'pink']);
});

test('buildConfig: ten habit sections with name, colour, steps and Remove, then Add, Header and Save', () => {
  const config = buildConfig(SEED, PALETTE);
  const sections = config.slice(0, 10);
  assert.ok(sections.every((item) => item.type === 'section'));
  sections.forEach((section, i) => {
    const [heading, name, color, steps, remove] = section.items;
    assert.equal(heading.id, `Heading${i}`);
    assert.deepEqual([remove.type, remove.id], ['button', `Remove${i}`]);
    assert.deepEqual([name.type, name.messageKey, name.attributes.maxlength, name.defaultValue],
      ['input', `Name[${i}]`, 24, SEED[i].name]);
    assert.deepEqual([color.type, color.messageKey, color.defaultValue], ['select', `Color[${i}]`, SEED[i].color]);
    assert.deepEqual(color.options.map((o) => o.value), PALETTE);
    assert.equal(color.options[0].label, 'Red');
    assert.deepEqual([steps.type, steps.messageKey], ['radiogroup', `MaxLevel[${i}]`]);
    assert.deepEqual(steps.options, [
      { label: 'Done or not', value: '1' },
      { label: 'Half, then full', value: '2' }
    ]);
  });
  const submits = config.filter((item) => item.type === 'submit');
  assert.deepEqual(submits, [{ type: 'submit', defaultValue: 'Save' }]);
  assert.deepEqual(config.slice(10).map((item) => item.id || item.type),
    ['AddHabit', 'AddNote', 'section', 'submit']);
  const [header] = config[12].items;
  assert.deepEqual([header.type, header.messageKey, header.label, header.defaultValue],
    ['radiogroup', 'Header', 'Header', '0']);
  assert.deepEqual(header.options, [
    { label: 'Dots, one per habit', value: '0' },
    { label: 'Date', value: '1' }
  ]);
});

test('sender: two failures then success is 3 sends 1000 ms apart, nothing pending', () => {
  const env = fakeEnv([false, false, true]);
  env.sender.save({ 10024: 1 });
  env.run();
  assert.deepEqual(env.sentAt, [0, 1000, 2000]);
  assert.equal(env.storage.getItem(PENDING_KEY), null);
});

test('sender: three failures keep the message pending; resendPending sends and clears it', () => {
  const env = fakeEnv([false, false, false, true]);
  env.sender.save({ 10000: 'Read', 10024: 1 });
  env.run();
  assert.equal(env.sentAt.length, 3);
  assert.deepEqual(JSON.parse(env.storage.getItem(PENDING_KEY)), { 10000: 'Read', 10024: 1 });

  env.sender.resendPending();
  env.run();
  assert.equal(env.sentAt.length, 4);
  assert.deepEqual(env.sent[3], { 10000: 'Read', 10024: 1 });
  assert.equal(env.storage.getItem(PENDING_KEY), null);
});

test('sender: a save the eight-slot page left pending is sent as it was', () => {
  const old = { 10024: 1 };
  for (let i = 0; i < 8; i++) Object.assign(old, { [10000 + i]: i ? '' : 'Read', [10008 + i]: 'red', [10016 + i]: 1 });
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
  assert.equal(saved[10000], 'Read');
});

test('sender: a late failure of an older save does not replace a newer one', () => {
  const env = fakeEnv([false, true, false, false]);
  env.sender.save({ 10000: 'A', 10024: 1 }); // fails at 0, retries at 1000 and 2000
  env.sender.save({ 10000: 'B', 10024: 1 }); // acknowledged at once
  env.run();
  assert.equal(env.storage.getItem(PENDING_KEY), null);
});

test('sender: a newer save cancels the retries of an older one', () => {
  const env = fakeEnv([false, true, true]); // A's retry would succeed if it were sent
  env.sender.save({ 10000: 'A', 10024: 1 });
  env.sender.save({ 10000: 'B', 10024: 1 });
  env.run();
  assert.deepEqual(env.sent.map((m) => m[10000]), ['A', 'B']);
  assert.equal(env.storage.getItem(PENDING_KEY), null);
});

test('sender: a save is kept when the app stops during its retries', () => {
  const env = fakeEnv([false, true]);
  env.storage.setItem(PENDING_KEY, JSON.stringify({ 10000: 'A', 10024: 1 }));
  env.sender.save({ 10000: 'B', 10024: 1 }); // nacked once; the app stops, so no retry runs

  env.newSender().resendPending();
  assert.deepEqual(env.sent.map((m) => m[10000]), ['B', 'B']);
  assert.equal(env.storage.getItem(PENDING_KEY), null);
});

test('sender: a late ack of an older save keeps the newer one pending', () => {
  const env = fakeEnv([]);
  const acks = [];
  const sender = createSender({ send: (msg, onAck) => acks.push(onAck), schedule: () => {}, storage: env.storage, keys: KEYS });
  sender.save({ 10000: 'A', 10024: 1 });
  sender.save({ 10000: 'B', 10024: 1 });

  acks[0]({});
  assert.equal(JSON.parse(env.storage.getItem(PENDING_KEY))[10000], 'B');
  acks[1]({});
  assert.equal(env.storage.getItem(PENDING_KEY), null);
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
  env.sender.save({ 10027: 'Floss', 10028: 'Draw', 10024: 1 });
  assert.deepEqual(usedSlots(env.storage).slice(8), [true, true]);
  env.sender.save({ 10027: '', 10024: 1 });
  assert.deepEqual(usedSlots(env.storage).slice(8), [false, true]);
});

test('usedSlots: after an older build\'s save each of its slots counts as used until an ack', () => {
  const env = fakeEnv([false, false, false, true]);
  env.storage.setItem('clay-settings', '{"Name[6]":"Swim"}');
  env.sender.save({ 10006: '', 10024: 1 });
  env.run();
  assert.equal(usedSlots(env.storage)[6], true); // Swim may still be on the watch
  assert.deepEqual(usedSlots(env.storage).slice(8), [false, false]); // it had eight
  env.sender.resendPending();
  assert.equal(usedSlots(env.storage)[6], false);
});

test('usedSlots: an emptied slot stays used until the watch acknowledges it', () => {
  const env = fakeEnv([false, false, false, true]);
  env.sender.save({ 10000: '', 10024: 1 });
  env.run();
  assert.equal(usedSlots(env.storage)[0], true);

  env.sender.resendPending();
  assert.equal(usedSlots(env.storage)[0], false);
  assert.equal(usedSlots(env.storage)[1], true); // not in the message: unchanged
});

test('usedSlots: a named slot is used from the first send, since its ack can get lost', () => {
  const env = fakeEnv([false, false, false]);
  env.sender.save({ 10006: 'Swim', 10024: 1 });
  env.run();
  env.sender.save({ 10006: '', 10024: 1 });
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
