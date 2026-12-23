// Settings page and sender (src/pkjs/settings.js, clay-config.js).
const test = require('node:test');
const assert = require('node:assert/strict');
const {
  PALETTE, SEED, PENDING_KEY, toMessage, messageFromResponse, sentNames, usedSlots, createSender
} = require('../src/pkjs/settings');
const { buildConfig } = require('../src/pkjs/clay-config');

const KEYS = { Name: 10100, Color: 10116, MaxLevel: 10132, Format: 10148 };
const OLD_NAME = 10000; // the numbers of earlier builds, now retired
const OLD_FORMAT = 10024;

test('toMessage on the Clay defaults gives the seed slots and Format 1', () => {
  const msg = toMessage(clayDefaults(buildConfig(SEED, PALETTE)), KEYS);
  const range = (from) => Array.from({ length: 8 }, (_, i) => msg[from + i]);
  assert.deepEqual(range(10100), ['Read', 'Meditate', 'Stretch', 'Journal', 'No social media', 'Water', '', '']);
  assert.deepEqual(range(10116), ['purple', 'teal', 'orange', 'blue', 'pink', 'yellow', 'red', 'green']);
  assert.deepEqual(range(10132), [2, 2, 2, 2, 1, 1, 1, 1]);
  assert.equal(msg[10148], 1);
  assert.equal(Object.keys(msg).length, 25);
});

test('names are trimmed and cut to 24 characters', () => {
  const name = (value) => toMessage({ 'Name[0]': { value } }, KEYS)[10100];
  assert.equal(name('  Read  '), 'Read');
  assert.equal(name('   '), '');
  assert.equal(name('abcdefghijklmnopqrstuvwxyz1234'), 'abcdefghijklmnopqrstuvwx');
  assert.equal(name('Crème brûlée'), 'Crème brûlée');
  assert.equal(name('ééééééééééééééééééééééééé').length, 24);
});

test('a slot without a name is left out whole, so the watch keeps it', () => {
  const msg = toMessage({ 'Color[3]': { value: 'red' }, 'MaxLevel[3]': { value: '2' } }, KEYS);
  assert.ok(!(10103 in msg) && !(10119 in msg) && !(10135 in msg));
  assert.deepEqual(Object.keys(msg), ['10148']);
});

test('names are also cut to 48 UTF-8 bytes at a character boundary', () => {
  const name = (value) => toMessage({ 'Name[0]': { value } }, KEYS)[10100];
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
    KEYS
  );
  assert.deepEqual([msg[10132], msg[10133], msg[10134], msg[10135], msg[10136]], [2, 1, 1, 1, 2]);
  assert.deepEqual([msg[10116], msg[10122], msg[10117]], ['purple', 'red', 'pink']);
});

test('buildConfig: 8 habit sections with name, colour, steps and Remove, then Add and Save', () => {
  const config = buildConfig(SEED, PALETTE);
  const sections = config.filter((item) => item.type === 'section');
  assert.equal(sections.length, 8);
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
  assert.deepEqual(config.slice(-3).map((item) => item.id || item.type), ['AddHabit', 'AddNote', 'submit']);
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

test('a page closed without saving gives no message, so nothing is sent', () => {
  const getSettings = () => assert.fail('getSettings called');
  assert.equal(messageFromResponse('', getSettings, KEYS), null);
  assert.equal(messageFromResponse(undefined, getSettings, KEYS), null);
  const saved = messageFromResponse('{}', () => ({ 'Name[0]': { value: 'Read' } }), KEYS);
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
  const msg = toMessage({ 'Name[0]': { value: ' Read ' }, 'Name[2]': { value: '水'.repeat(20) } }, KEYS);
  assert.deepEqual(sentNames(msg, KEYS), { 'Name[0]': 'Read', 'Name[2]': '水'.repeat(16) });
});

test('usedSlots: the seed habits before any save, also when the stored value is damaged', () => {
  const env = fakeEnv([]);
  const seed = [true, true, true, true, true, true, false, false];
  assert.deepEqual(usedSlots(env.storage), seed);
  env.storage.setItem('habitz-used-slots', '{oops');
  assert.deepEqual(usedSlots(env.storage), seed);
});

test('usedSlots: after an older build\'s save every slot counts as used until an ack', () => {
  const env = fakeEnv([false, false, false, true]);
  env.storage.setItem('clay-settings', '{"Name[6]":"Swim"}');
  env.sender.save({ 10106: '', 10148: 1 });
  env.run();
  assert.equal(usedSlots(env.storage)[6], true); // Swim may still be on the watch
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
