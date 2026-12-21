// The phone-side wiring (src/pkjs/index.js), run on stand-ins for Pebble and Clay: the order it
// reads and writes localStorage in. Clay's getSettings and setSettings both write
// clay-settings, as the real ones do.
const test = require('node:test');
const assert = require('node:assert/strict');
const Module = require('node:module');

test('a fresh install: its first save, not yet acknowledged, leaves slots 7 and 8 free', () => {
  const phone = loadPhone();
  phone.open();
  phone.close({ 'Name[0]': { value: 'Read' } });
  assert.deepEqual(phone.open().usedSlots.slice(6), [false, false]);
});

test('after an older build\'s save every slot still counts as used', () => {
  const phone = loadPhone({ 'clay-settings': '{"Name[6]":"Swim"}' });
  phone.open();
  phone.close({ 'Name[0]': { value: 'Read' } });
  assert.deepEqual(phone.open().usedSlots, Array(8).fill(true));
});

// open() shows the settings page and returns what it gets; close(values) saves it. The watch
// never acknowledges.
function loadPhone(stored = {}) {
  const store = new Map(Object.entries(stored));
  const listeners = {};
  let clay;

  class Clay {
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
      openURL() {},
      sendAppMessage() {}
    },
    localStorage: {
      getItem: (k) => (store.has(k) ? store.get(k) : null),
      setItem: (k, v) => store.set(k, String(v)),
      removeItem: (k) => store.delete(k)
    }
  };
  const stubs = {
    '@rebble/clay': Clay,
    message_keys: { Name: 10000, Color: 10008, MaxLevel: 10016, Format: 10024 }
  };
  const load = Module._load;
  Module._load = (request, ...rest) => stubs[request] || load(request, ...rest);
  Object.assign(globalThis, globals);
  try {
    delete require.cache[require.resolve('../src/pkjs/index')];
    require('../src/pkjs/index');
  } finally {
    Module._load = load;
  }

  return {
    open() {
      listeners.showConfiguration();
      return clay.meta.userData;
    },
    close: (values) => listeners.webviewclosed({ response: JSON.stringify(values) })
  };
}
