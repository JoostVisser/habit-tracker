// The phone-side wiring (src/pkjs/index.js), run on stand-ins for Pebble and Clay: the order it
// reads and writes localStorage in. Clay's getSettings and setSettings both write
// clay-settings, as the real ones do.
const test = require('node:test');
const assert = require('node:assert/strict');
const Module = require('node:module');
const { execFileSync } = require('node:child_process');

test('a fresh install: its first save, not yet acknowledged, leaves slots 7 to 10 free', () => {
  const phone = loadPhone();
  phone.open();
  phone.close({ 'Name[0]': { value: 'Read' } });
  assert.deepEqual(phone.open().usedSlots.slice(6), [false, false, false, false]);
});

test('without a record of the used slots, a habit the page has stored can still be removed', () => {
  const phone = loadPhone({ 'clay-settings': '{"Name[6]":"Swim"}' });
  phone.open();
  phone.close(names(['Read']));
  assert.equal(phone.sent[0][10106], '');
  assert.ok(!(10107 in phone.sent[0])); // never named
  assert.deepEqual(phone.open().usedSlots.slice(6), [true, false, false, false]); // until the ack
});

test('with every slot of the eight-slot page in use, Add takes the ninth and the tenth', () => {
  const phone = loadPhone({ 'habitz-used-slots': JSON.stringify(Array(8).fill(true)) });
  const { usedSlots, createHabitSlots } = phone.open();
  const slots = createHabitSlots(['A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', '', ''], usedSlots);
  assert.deepEqual([slots.addState(), slots.add(), slots.add(), slots.add()], ['add', 8, 9, -1]);
});

test('a phone that lost its storage sends nothing for slots 7 to 10', () => {
  const phone = loadPhone();
  phone.open();
  phone.close(names(['Read', 'Meditate', 'Stretch', 'Journal', 'No social media', 'Water']));
  const sent = Object.keys(phone.sent[0]).map(Number);
  const slots1To6 = (first) => Array.from({ length: 6 }, (_, i) => first + i);
  assert.deepEqual(sent, [...slots1To6(10100), ...slots1To6(10116), ...slots1To6(10132), 10148]);
});

test('a removed habit is sent as an empty slot', () => {
  const phone = loadPhone();
  phone.open();
  phone.close(names(['Read', '', '', '', '', '', '', '', '', 'Draw']));
  phone.close(names(['Read']));
  assert.equal(phone.sent[1][10109], '');
  assert.ok(!(10108 in phone.sent[1])); // never used
});

test('a name with $ or </script> comes back whole after a save, through the real Clay', () => {
  const plain = pageOf(['Read', 'x']);
  for (const name of ["a$'b", 'a$$b', '$$META$$', '</script>x', 'a$&b', 'a$`b', '100%', '\u0001x', '\u000150%']) {
    const phone = loadPhone({}, realClay);
    phone.open();
    phone.close(names(['Read', name]));
    assert.equal(phone.sent[0][10101], name);
    check(phone, name);
    // The same when an older build stored it.
    check(loadPhone({ 'clay-settings': JSON.stringify({ 'Name[0]': 'Read', 'Name[1]': name }) }, realClay), name);
  }

  function check(phone, name) {
    const page = phone.openPage();
    assert.equal(page.settings['Name[0]'], 'Read');
    const got = page.settings['Name[1]'];
    assert.equal(got[0] === '\u0001' ? decodeURIComponent(got.slice(1)) : got, name);
    assert.equal(page.scriptEnds, plain.scriptEnds);
    assert.equal(phone.stored()['Name[1]'], name); // kept as it is, for any build to read
  }
});

test('names stay stored as typed when making the page fails', () => {
  const names = { 'Name[0]': 'Read', 'Name[1]': "a$'b" };
  const phone = loadPhone({ 'clay-settings': JSON.stringify(names) });
  phone.failPage();
  assert.throws(() => phone.open(), /no page/);
  assert.deepEqual(phone.stored(), names);
});

test('opening the page of a fresh install stores nothing', () => {
  const phone = loadPhone({}, realClay);
  phone.openPage();
  assert.deepEqual(phone.stored(), null);
});

function pageOf(list) {
  const stored = Object.fromEntries(list.map((name, i) => [`Name[${i}]`, name]));
  return loadPhone({ 'clay-settings': JSON.stringify(stored) }, realClay).openPage();
}

// The package's own bundle, as the watch app gets it; npm leaves it zipped.
function realClay() {
  const zip = require.resolve('@rebble/clay/dist.zip');
  const source = execFileSync('unzip', ['-p', zip, 'js/index.js'], { encoding: 'utf8', maxBuffer: 1e7 });
  const bundle = new Module('clay-bundle');
  bundle.paths = module.paths;
  bundle._compile(source, 'clay-bundle.js');
  return bundle.exports;
}

// The page's names: one per slot, the rest empty.
function names(list) {
  return Object.fromEntries(Array.from({ length: 10 }, (_, i) => [`Name[${i}]`, { value: list[i] || '' }]));
}

// open() shows the settings page and returns what it gets; close(values) saves it. The watch
// never acknowledges. After failPage(), making the page throws. openPage(), with the real Clay, runs the page's first script and returns the
// settings it holds.
function loadPhone(stored = {}, loadClay = null) {
  const store = new Map(Object.entries(stored));
  const listeners = {};
  const sent = [];
  let clay;
  let url;

  class FakeClay {
    constructor() {
      this.meta = {};
      clay = this;
    }
    generateUrl() {
      return 'url';
    }
    getSettings(response) {
      const values = JSON.parse(response);
      this.setSettings(Object.fromEntries(Object.entries(values).map(([k, v]) => [k, v.value])));
      return values;
    }
    setSettings(values) {
      const before = JSON.parse(store.get('clay-settings') || '{}');
      store.set('clay-settings', JSON.stringify({ ...before, ...values }));
    }
  }

  const globals = {
    Pebble: {
      addEventListener: (type, handler) => { listeners[type] = handler; },
      openURL: (opened) => { url = opened; },
      sendAppMessage: (msg) => sent.push(msg)
    },
    localStorage: {
      getItem: (k) => (store.has(k) ? store.get(k) : null),
      setItem: (k, v) => store.set(k, String(v)),
      removeItem: (k) => store.delete(k)
    }
  };
  const stubs = {
    '@rebble/clay': FakeClay,
    message_keys: require('../package.json').pebble.messageKeys
  };
  const load = Module._load;
  Module._load = (request, ...rest) => stubs[request] || load(request, ...rest);
  Object.assign(globalThis, globals);
  try {
    if (loadClay) {
      const RealClay = loadClay();
      stubs['@rebble/clay'] = function (...args) { return (clay = new RealClay(...args)); };
    }
    delete require.cache[require.resolve('../src/pkjs/index')];
    require('../src/pkjs/index');
  } finally {
    Module._load = load;
  }

  return {
    sent,
    open() {
      listeners.showConfiguration();
      return clay.meta.userData;
    },
    openPage() {
      listeners.showConfiguration();
      const html = decodeURIComponent(url.replace(/^data:text\/html;charset=utf-8,/, ''));
      const window = {};
      new Function('window', html.match(/<script>([^]*?)<\/script>/)[1])(window);
      return { settings: window.claySettings, scriptEnds: html.split('</script>').length };
    },
    failPage() {
      clay.generateUrl = () => { throw new Error('no page'); };
    },
    stored: () => JSON.parse(store.get('clay-settings') || 'null'),
    close: (values) => listeners.webviewclosed({ response: JSON.stringify(values) })
  };
}
