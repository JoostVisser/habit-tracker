// The settings page without a browser, for habits-page.test.js: elements that hold their place in a
// tree and pass events on as a browser does, and Clay's items on them, made from the real config with
// the parts of Clay's templates that the page's script uses. It has no layout: everything is at 0.
const assert = require('node:assert/strict');
const page = require('../src/pkjs/habits-page');
const frame = require('../src/pkjs/page-frame');
const { readBackup, missingLines } = require('../src/pkjs/backup-text');
const { buildConfig } = require('../src/pkjs/clay-config');
const { SLOT_COLORS, PALETTE, LEAVE_OUT, pageValues } = require('../src/pkjs/settings');

// Six habits in the first slots, the rest empty. The first four can be half done.
const SAMPLE_NAMES = ['Read', 'Meditate', 'Stretch', 'Journal', 'No social media', 'Water', '', '', '', ''];
const SAMPLE_STEPS = [2, 2, 2, 2, 1, 1, 1, 1, 1, 1];

// habitsPage run from its source on a watch with habits of these names, one per slot, the rest empty.
// backup: the watch's, as text. copy: whether the browser copies. userData: what else the phone gives
// the page, such as backupMissing. values: other values from the watch, {'Color[0]': 'red', ...}. used: the slots
// that are taken without a habit that shows, unreadable: those with a habit that can't be read.
// tap() is what a finger does on an element or on an item's button, choose() on a radio button; type()
// fills in a habit's name, answer() is what Clay sends of the fields after Save, paste() the field to put a backup back, press() a key in a field. Every
// function here goes through the page's own events. copied: what the page copied. scrolled: the ids of
// the items that were scrolled into view. location is the window's. restoreRowAt: how far below the top
// the restore row stands.
function fakePage(names, backup = '', copy = () => true, userData = {}, values = {},
  { restoreRowAt = 0, used = [], unreadable = [] } = {}) {
  const scrolled = [];
  const copied = [];
  const window = { returnTo: 'back#', location: { href: 'page' } };
  const document = fakeDocument((text) => copy() && copied.push(text) > 0);
  const form = document.body.appendChild(document.createElement('form'));
  const habits = names.flatMap((name, slot) => (name ? [{ slot, name, maxLevel: SAMPLE_STEPS[slot] }] : []));
  const shown = {
    values: { ...pageValues({ habits, header: 'dots', weekStart: 0, listDays: 0, textSize: 0 }), ...values },
    used: SAMPLE_NAMES.map((_, i) => Boolean(names[i]) || used.includes(i) || unreadable.includes(i)),
    unreadable
  };
  const { items, byKey } = buildItems(document, form, scrolled);
  const restoreRow = items.RestoreHeading.$element[0].parentNode;
  restoreRow.getBoundingClientRect = () => ({ top: restoreRowAt, bottom: restoreRowAt, height: 0 });
  const clayConfig = {
    EVENTS: { AFTER_BUILD: 'AFTER_BUILD' },
    $rootContainer: [form],
    meta: { userData: { css: 'body {}', createFrame: fromSource(frame.createFrame),
      createChanges: fromSource(frame.createChanges), weekStrip: fromSource(frame.weekStrip),
      createHabitSlots: fromSource(page.createHabitSlots),
      describeBackup: fromSource(page.describeBackup), habits: encodeURIComponent(JSON.stringify(shown)), leaveOut: LEAVE_OUT,
      backup: encodeURIComponent(backup), backupMissing: [], copies: [], notSavedToday: false, readBackup, missingLines,
      restoring: false, restoreFailed: '', watch: '', ...userData } },
    getItemById: (id) => items[id],
    getItemByMessageKey: (key) => byKey[key],
    on: (event, handler) => handler()
  };
  new Function('document', 'window', `return ${page.habitsPage.toString()}`)(document, window).call(clayConfig);

  const all = (selector) => form.querySelectorAll(selector);
  const section = (i) => items[`Heading${i}`].$element[0].parentNode;
  const shownText = (id) => (isSeen(items[id].$element[0]) ? items[id].$manipulatorTarget[0].textContent : '');
  const nameField = (i) => byKey[`Name[${i}]`].$manipulatorTarget[0];
  const row = (id) => items[id].$element[0].querySelector('button');
  const tap = (target) => {
    const element = typeof target === 'string' ? items[target].$manipulatorTarget[0] : target;
    assert.ok(isSeen(element), 'only what shows can be tapped');
    element.focus();
    const click = element.dispatch('click');
    if (element.getAttribute('type') === 'submit' && !click.defaultPrevented) return form.dispatch('submit');
    return click;
  };
  const type = (i, name) => {
    nameField(i).value = name;
    nameField(i).dispatch('input');
  };
  return {
    items: { ...byKey, ...items },
    document,
    form,
    scrolled,
    copied,
    location: window.location,
    all,
    tap,
    type,
    choose(key, value) {
      const inputs = byKey[key].$element[0].querySelectorAll('input');
      inputs.forEach((input) => { input.checked = input.getAttribute('value') === value; });
      const input = inputs.find((one) => one.checked);
      input.dispatch('click');
      input.dispatch('change'); // older web views send no 'input' for a radio button
    },
    press: (element, key, keyCode) => element.dispatch('keydown', { key, keyCode }),
    // The Save button; true when the page lets Clay send its values.
    save: () => !tap('Save').defaultPrevented,
    nameField,
    answer: () => Object.fromEntries(Object.keys(byKey).map((key) => [key, { value: byKey[key].get() }])),
    // What Save would send of a habit: its name, colour and steps.
    valuesOf: (i) => ['Name', 'Color', 'MaxLevel'].map((field) => byKey[`${field}[${i}]`].get()),
    tabs: () => all('button').filter((button) => button.getAttribute('role') === 'tab'),
    showTab: (i) => tap(all('button').filter((button) => button.getAttribute('role') === 'tab')[i]),
    row,
    openRow: (id) => tap(row(id)),
    isOpen: (id) => row(id).getAttribute('aria-expanded') === 'true',
    // The ids of the headings of the rows that are open, on either tab.
    openRows: () => Object.keys(items).filter((id) => /^Heading|^(Backup|Saved|Restore|Help)Heading/.test(id) &&
      row(id).getAttribute('aria-expanded') === 'true'),
    isSeen,
    shownText,
    status: () => all('.status')[0].textContent,
    area: () => items.BackupText.$element[0].querySelector('textarea'),
    paste(text) {
      const area = items.RestoreText.$element[0].querySelector('textarea');
      area.value = text;
      area.dispatch('input');
    },
    // The titles and kinds of the saved backups that show.
    savedCopies: () => [0, 1].filter((i) => isSeen(items[`SavedCopy${i}`].$element[0]))
      .map((i) => linesOf(items[`SavedCopy${i}`])),
    savedArea: () => items.SavedText.$element[0].querySelector('textarea'),
    restoreArea: () => items.RestoreText.$element[0].querySelector('textarea'),
    // The lines under the pasted text, '' when they are hidden.
    restoreNote: () => (items.RestoreNote.hidden ? '' : linesOf(items.RestoreNote).join('\n')),
    heading: (i) => row(`Heading${i}`).textContent,
    // What the line below Remove shows, '' when it is hidden.
    removeNote: (i) => (items[`RemoveNote${i}`].hidden ? '' : items[`RemoveNote${i}`].$manipulatorTarget[0].textContent),
    section,
    isHidden: (i) => section(i).classList.contains('hide')
  };
}

// As the page gets it.
function fromSource(fn) {
  return new Function(`return ${fn.toString()}`)();
}

// The lines that the page's showLines put in an item.
function linesOf(item) {
  return item.$manipulatorTarget[0].children.map((line) => line.textContent);
}

function isSeen(element) {
  for (let at = element; at; at = at.parentNode) if (at.classList.contains('hide')) return false;
  return true;
}

// Clay's build: an element per item, sections around them, each with its default.
function buildItems(document, form, scrolled) {
  const items = {};
  const byKey = {};
  const build = (config, parent) => config.forEach((itemConfig) => {
    if (itemConfig.type === 'section') {
      const section = parent.appendChild(document.createElement('div'));
      section.className = 'section';
      return build(itemConfig.items, section);
    }
    const item = fakeItem(document, itemConfig);
    if (itemConfig.id) items[itemConfig.id] = item;
    if (itemConfig.messageKey) byKey[itemConfig.messageKey] = item;
    item.$element[0].scrollIntoView = () => scrolled.push(itemConfig.id);
    item.set(itemConfig.defaultValue);
    parent.appendChild(item.$element[0]);
  });
  build(buildConfig(SLOT_COLORS, PALETTE), form);
  return { items, byKey };
}

const TARGETS = { heading: 'h4', text: 'p', input: 'input', button: 'button', submit: 'button', radiogroup: 'div' };

function fakeItem(document, config) {
  assert.ok(config.type in TARGETS, config.type);
  const element = document.createElement('div');
  const target = element.appendChild(document.createElement(TARGETS[config.type]));
  if (config.type === 'button' || config.type === 'submit') target.setAttribute('type', config.type);
  (config.type === 'radiogroup' ? config.options : []).forEach((option) => {
    const label = target.appendChild(document.createElement('label'));
    const input = label.appendChild(document.createElement('input'));
    input.setAttribute('type', 'radio');
    input.setAttribute('value', option.value);
  });
  if (config.type === 'radiogroup') target.className = 'radio-group';
  const checked = () => element.querySelectorAll('input').find((input) => input.checked);
  const access = {
    input: [() => target.value, (value) => { target.value = value; }],
    // A value that no button has checks none and leaves the one that was.
    radiogroup: [() => (checked() ? checked().getAttribute('value') : undefined), (value) => {
      const inputs = element.querySelectorAll('input');
      const chosen = inputs.find((input) => input.getAttribute('value') === value);
      if (chosen) inputs.forEach((input) => { input.checked = input === chosen; });
    }]
  }[config.type] || [() => target.textContent, (value) => { target.textContent = value; }];
  return {
    config,
    $element: [element],
    $manipulatorTarget: [config.type === 'radiogroup' ? element : target],
    get: access[0],
    set: access[1],
    on: (type, handler) => target.addEventListener(type, handler),
    hide: () => element.classList.add('hide'),
    show: () => element.classList.remove('hide'),
    get hidden() { return element.classList.contains('hide'); }
  };
}

function fakeDocument(copyText) {
  const document = {
    activeElement: null,
    selected: null,
    listeners: [],
    addEventListener: (type, handler, capture) => document.listeners.push({ type, handler, capture: Boolean(capture) }),
    createElement: (tag) => new FakeElement(document, tag),
    createTextNode: (text) => Object.assign(new FakeElement(document, '#text'), { textContent: text }),
    execCommand(command) {
      assert.equal(command, 'copy');
      return copyText(document.selected);
    }
  };
  document.head = document.createElement('head');
  document.body = document.createElement('body');
  return document;
}

class FakeElement {
  constructor(document, tag) {
    // Hidden: a failing assert prints the element, and with these the whole page many times over.
    for (const [key, value] of Object.entries({ document, parentNode: null, listeners: [] })) {
      Object.defineProperty(this, key, { value, writable: true });
    }
    Object.assign(this, { tagName: tag.toUpperCase(), children: [], attributes: {}, style: {}, value: '',
      checked: false, scrollTop: 0, text: '', writes: 0 }); // writes: how often its text was set, which a screen reader can say each time
    const names = () => (this.attributes.class || '').split(' ').filter(Boolean);
    const put = (list) => { this.attributes.class = list.join(' '); };
    this.classList = {
      contains: (name) => names().includes(name),
      add: (name) => put([...names().filter((one) => one !== name), name]),
      remove: (name) => put(names().filter((one) => one !== name)),
      toggle: (name, on) => (on ? this.classList.add(name) : this.classList.remove(name))
    };
  }

  get className() { return this.attributes.class || ''; }
  set className(value) { this.attributes.class = value; }
  get id() { return this.attributes.id || ''; }
  set id(value) { this.attributes.id = value; }
  get type() { return this.attributes.type || ''; }
  set type(value) { this.attributes.type = value; }
  get textContent() { return this.text + this.children.map((child) => child.textContent).join(''); }
  set textContent(value) { // takes the children away, as the browser does
    [...this.children].forEach((child) => child.remove());
    this.text = String(value);
    this.writes += 1;
  }

  setAttribute(name, value) { this.attributes[name] = String(value); }
  getAttribute(name) { return name in this.attributes ? this.attributes[name] : null; }
  removeAttribute(name) { delete this.attributes[name]; }

  get nextSibling() {
    const siblings = this.parentNode.children;
    return siblings[siblings.indexOf(this) + 1] || null;
  }

  appendChild(child) { return this.insertBefore(child, null); }
  insertBefore(child, before) {
    if (before === child) before = child.nextSibling; // as a browser: it stays where it is
    child.remove();
    const at = before ? this.children.indexOf(before) : this.children.length;
    assert.ok(at >= 0);
    this.children.splice(at, 0, child);
    child.parentNode = this;
    return child;
  }
  removeChild(child) {
    assert.equal(child.parentNode, this);
    child.remove();
  }
  remove() {
    if (this.parentNode) this.parentNode.children.splice(this.parentNode.children.indexOf(this), 1);
    this.parentNode = null;
  }

  contains(other) { return other === this || this.children.some((child) => child.contains(other)); }
  // A tag or a class.
  querySelectorAll(selector) {
    const isIt = (element) => (selector.startsWith('.') ? element.classList.contains(selector.slice(1))
      : element.tagName === selector.toUpperCase());
    return this.children.flatMap((child) => [...(isIt(child) ? [child] : []), ...child.querySelectorAll(selector)]);
  }
  querySelector(selector) { return this.querySelectorAll(selector)[0] || null; }

  addEventListener(type, handler, capture) { this.listeners.push({ type, handler, capture: Boolean(capture) }); }
  dispatch(type, fields) {
    let stopped = false;
    const event = { type, target: this, defaultPrevented: false, ...fields,
      preventDefault() { event.defaultPrevented = true; },
      stopPropagation() { stopped = true; } };
    const path = [];
    for (let at = this; at; at = at.parentNode) path.push(at);
    path.push(this.document);
    for (const [capture, nodes] of [[true, [...path].reverse()], [false, path]]) {
      for (const node of nodes) {
        if (stopped) return event;
        node.listeners.filter((one) => one.type === type && one.capture === capture)
          .forEach((one) => one.handler.call(node, event));
      }
    }
    return event;
  }

  // As a browser: only what shows and is a field, a button or has a tabindex.
  focus() {
    const canFocus = ['INPUT', 'TEXTAREA', 'BUTTON'].includes(this.tagName) || 'tabindex' in this.attributes;
    if (canFocus && isSeen(this)) this.document.activeElement = this;
  }
  blur() { if (this.document.activeElement === this) this.document.activeElement = this.document.body; }
  setSelectionRange(from, to) { this.document.selected = this.value.slice(from, to); }
  scrollIntoView() {}
  getBoundingClientRect() { return { top: 0, bottom: 0, height: 0 }; }
}

module.exports = { fakePage, fromSource, linesOf, SAMPLE_NAMES };
