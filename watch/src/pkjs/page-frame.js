// What the settings page is built on, apart from what is in it: its tabs, its rows that open and its
// Save bar, what counts as an unsaved change, and the days of the example strip. Copied into the page
// with toString(), so the rules at the top of habits-page.js hold here too.

// Runs in the page: puts the elements that Clay made into two or more tabs, with a bar with the Save
// button below them. tabs: [{title: 'Habits', elements: [...]}, ...]. Shows the first one.
function createFrame(document, form, tabs, saveElement) {
  var list = make('div', 'tabs');
  var middle = make('div', 'middle'); // what scrolls
  var bar = make('div', 'save-bar');
  var status = make('div', 'status');
  var shown = 0;
  var rowCount = 0;

  list.setAttribute('role', 'tablist');
  status.setAttribute('role', 'status');
  var parts = tabs.map(makeTab);
  bar.appendChild(status);
  bar.appendChild(saveElement);
  form.appendChild(list);
  form.appendChild(middle);
  form.appendChild(bar);
  render();
  showUnsaved([], false);

  return { showTab: showTab, createRows: createRows, showUnsaved: showUnsaved };

  function makeTab(tab, i) {
    var button = makeButton('tab-' + i);
    button.textContent = tab.title;
    button.setAttribute('role', 'tab');
    button.setAttribute('aria-controls', 'tab-panel-' + i);
    button.addEventListener('click', function () { showTab(i); });
    button.addEventListener('keydown', function (event) {
      var step = event.keyCode === 39 ? 1 : event.keyCode === 37 ? -1 : 0; // Right, Left
      if (step === 0) return;
      event.preventDefault();
      showTab((i + step + tabs.length) % tabs.length);
      parts[shown].button.focus();
    });
    list.appendChild(button);

    var panel = make('div', '');
    panel.id = 'tab-panel-' + i;
    panel.setAttribute('role', 'tabpanel');
    panel.setAttribute('aria-labelledby', button.id);
    tab.elements.forEach(function (element) { panel.appendChild(element); });
    middle.appendChild(panel);

    var mark = null;
    return { button: button, panel: panel, setMark: setMark };

    // The dot, which a screen reader gets as words after the tab's name.
    function setMark(on) {
      if (on === (mark !== null)) return;
      if (on) {
        mark = make('span', 'dot');
        var words = make('span', 'unseen');
        words.textContent = ', Unsaved changes';
        mark.appendChild(words);
        button.appendChild(mark);
      } else {
        button.removeChild(mark);
        mark = null;
      }
    }
  }

  function showTab(i) {
    if (i === shown) return;
    shown = i;
    render();
    middle.scrollTop = 0;
  }

  function render() {
    parts.forEach(function (part, i) {
      part.button.setAttribute('aria-selected', String(i === shown));
      part.button.setAttribute('tabindex', i === shown ? '0' : '-1');
      part.panel.classList.toggle('hide', i !== shown);
    });
  }

  // unsaved: per tab, whether it has unsaved changes. notRestored: whether a checked backup waits for its
  // own button, as Save doesn't put it back: the bar says that first.
  function showUnsaved(unsaved, notRestored) {
    var text = notRestored ? 'Backup not restored' : unsaved.some(Boolean) ? 'Unsaved changes' : 'No changes';
    // Only when it changes: a screen reader says it each time it is written.
    if (status.textContent !== text) status.textContent = text;
    parts.forEach(function (part, i) { part.setMark(Boolean(unsaved[i])); });
  }

  // Rows of which one at a time is open.
  function createRows() {
    var rows = [];
    return { add: add };

    // Makes the section that Clay's heading item is in a row: its title a button that opens and closes
    // the rest of it.
    function add(heading) {
      var headingElement = heading.$element[0];
      var section = headingElement.parentNode;
      var target = heading.$manipulatorTarget[0];
      var button = makeButton('row-' + rowCount);
      var title = make('span', 'title');
      var panel = make('div', 'panel');
      panel.id = 'row-panel-' + rowCount++;
      title.textContent = target.textContent;
      button.setAttribute('aria-controls', panel.id);
      button.appendChild(title);
      button.appendChild(make('span', 'arrow'));
      target.textContent = '';
      target.appendChild(button);
      [].slice.call(section.children).forEach(function (child) {
        if (child !== headingElement) panel.appendChild(child);
      });
      section.appendChild(panel);
      section.classList.remove('section');
      section.classList.add('row');

      var row = { button: button, title: title, close: close, show: show, addNote: addNote };
      var isOpen = false;
      rows.push(row);
      button.addEventListener('click', tap);
      close();
      return row;

      // A row that closes above it doesn't move this one away from the finger.
      function tap() {
        var top = topOf(button);
        if (isOpen) close();
        else open();
        middle.scrollTop += topOf(button) - top;
        if (isOpen) bringIntoView();
      }

      // All of it, or as much as there is room for below its title.
      function bringIntoView() {
        var above = topOf(section) - topOf(middle);
        var below = section.getBoundingClientRect().bottom - middle.getBoundingClientRect().bottom;
        middle.scrollTop += Math.min(Math.max(below, 0), above);
      }

      function open() {
        rows.forEach(function (other) { if (other !== row) other.close(); });
        setOpen(true);
      }

      function close() {
        setOpen(false);
      }

      // Opens it at the top, as the keyboard covers the bottom. field: what gets the focus, if anything.
      function show(field) {
        open();
        if (field) field.focus();
        middle.scrollTop += topOf(section) - topOf(middle);
      }

      // A word beside the title, also while the row is closed. After a comma for a screen reader.
      function addNote(word) {
        var comma = make('span', 'unseen');
        var note = make('span', 'note');
        comma.textContent = ', ';
        note.textContent = word;
        title.appendChild(comma);
        title.appendChild(note);
      }

      function setOpen(on) {
        isOpen = on;
        button.setAttribute('aria-expanded', String(on));
        panel.classList.toggle('hide', !on);
      }
    }
  }

  function topOf(element) {
    return element.getBoundingClientRect().top;
  }

  // Without its type, a button in a form saves.
  function makeButton(id) {
    var button = make('button', '');
    button.type = 'button';
    button.id = id;
    return button;
  }

  function make(tag, className) {
    var element = document.createElement(tag);
    element.className = className;
    return element;
  }
}

// What differs from the page as it opened. opened, and what the returned function gets: {habits: per
// slot {name, color, steps} or null when none shows, settings: {Header: '0', ...}}. So a habit added and
// removed again is no change, and one without a name is.
function createChanges(opened) {
  var before = comparable(opened);
  return function (state) {
    var now = comparable(state);
    return { habits: now.habits !== before.habits, settings: now.settings !== before.settings };
  };

  function comparable(state) {
    return {
      habits: JSON.stringify(state.habits.map(function (habit) {
        return habit && [habit.name.trim(), habit.color, habit.steps];
      })),
      settings: JSON.stringify(state.settings)
    };
  }
}

// The seven days that the list on the watch shows on a Tuesday, for these values of the settings "Week
// starts on" and "Days in the list": per day {letter, kind}, kind 'on', 'off', 'today' or 'later'. Which
// days are on is only an example.
function weekStrip(weekStart, listDays) {
  var TUESDAY = 1; // counted from Monday, as weekStart is
  var today = listDays === '1' ? (TUESDAY - Number(weekStart) + 7) % 7 : 6;
  return [0, 1, 2, 3, 4, 5, 6].map(function (column) {
    var ago = today - column;
    return {
      letter: 'MTWTFSS'.charAt((TUESDAY - ago + 7) % 7),
      kind: ago < 0 ? 'later' : ago === 0 ? 'today' : ago % 3 === 0 ? 'off' : 'on'
    };
  });
}

module.exports = { createFrame: createFrame, createChanges: createChanges, weekStrip: weekStrip };
