// The settings page's own script: shows only the slots that hold a habit, with "Add habit" and
// "Remove habit", the backup's text, and the field to put one back. The functions are copied into the page
// with toString() (habitsPage as Clay's custom function, the others and backup-text.js's readBackup and
// missingLines through clay.meta.userData), so none may use anything from outside itself. ES5, and no "$"
// followed by "$", "&", "`" or a quote: Clay inserts the source with String.replace.

// Runs in the page, with the ClayConfig as `this`.
function habitsPage() {
  var clayConfig = this;
  var REMOVE = 'Remove habit';
  var REMOVE_ASK = 'Remove, with its history?';
  var REMOVE_ASK_NEW = 'Remove this new habit?';
  var NOTES = {
    add: '',
    full: 'Ten habits is the most.',
    saveFirst: 'To add another habit, save first: the place of a removed habit is free once ' +
      'the watch has the change.'
  };
  var ABOUT_INCOMPLETE = 'The habits and days that the watch could read and save. Copy this text ' +
    'and keep it somewhere safe, such as a note or an e-mail to yourself.';
  var NO_BACKUP = 'The watch didn\'t send its habits. Close this page and open it again.';
  var RESTORING = 'A backup is being restored. Close this page and open it again in a moment.';
  var RESTORE_FAILED = {
    late: 'The last restore didn\'t reach the watch. Nothing was changed. Paste the backup again to retry.',
    refused: 'The last restore failed. Nothing was changed. Paste the backup again to retry.'
  };
  var ABOUT_RESTORE_ONLY = 'Paste the text of a backup here. It replaces every habit and day on the ' +
    'watch. This can\'t be undone.'; // without a current backup to copy first
  var CHECK = 'Check backup';
  var REPLACE = 'Replace everything on the watch';
  var REPLACE_ASK = 'Replace all habits and days?';

  clayConfig.on(clayConfig.EVENTS.AFTER_BUILD, function () {
    var userData = clayConfig.meta.userData;
    if (userData.restoring) return showOnly(clayConfig.getItemById('TopNote'), RESTORING);
    showTopNote(RESTORE_FAILED[userData.restoreFailed]);
    showHabits();
    showBackup(decodeURIComponent(userData.backup), userData.backupMissing);
    showRestore();
  });

  function showOnly(item, text) {
    var element = item.$element[0];
    [].forEach.call(element.parentNode.children, function (child) {
      child.classList.toggle('hide', child !== element);
    });
    item.set(text);
  }

  function showTopNote(text) {
    var note = clayConfig.getItemById('TopNote');
    if (text) note.set(text);
    else note.hide();
  }

  function showHabits() {
    var userData = clayConfig.meta.userData;
    var sections = findSections(userData.usedSlots.length);
    sections.forEach(function (section) {
      section.name.set(unescapeName(section.name.get()));
    });
    var slots = userData.createHabitSlots(typedNames(), userData.usedSlots);
    var addButton = clayConfig.getItemById('AddHabit');
    var addNote = clayConfig.getItemById('AddNote');
    var asking = -1; // the slot whose Remove button asks for the second tap

    sections.forEach(function (section, i) {
      section.name.$manipulatorTarget[0].addEventListener('input', render);
      section.remove.on('click', function () {
        if (asking === i) {
          slots.remove(i);
          asking = -1;
        } else {
          asking = i;
        }
        render();
        if (asking === i && !slots.isNew(i)) {
          section.removeNote.$element[0].scrollIntoView({ block: 'nearest' });
        }
      });
    });

    addButton.on('click', function () {
      var i = slots.add();
      if (i < 0) return;
      sections[i].name.set('');
      render();
      sections[i].name.$manipulatorTarget[0].focus();
      sections[i].element.scrollIntoView(); // to the top: the keyboard covers the bottom
    });

    // A tap anywhere else takes the question back. Capture: before the buttons' own handlers.
    document.addEventListener('click', function (event) {
      if (asking < 0 || sections[asking].remove.$element[0].contains(event.target)) return;
      asking = -1;
      render();
    }, true);

    // Clay reads the fields in its own submit handler on the form; capture runs before it.
    document.addEventListener('submit', function () {
      slots.namesToSave(typedNames()).forEach(function (name, i) {
        sections[i].name.set(name);
      });
    }, true);

    render();

    function typedNames() {
      return sections.map(function (section) {
        return section.name.get();
      });
    }

    function render() {
      sections.forEach(function (section, i) {
        section.element.classList.toggle('hide', !slots.isShown(i));
        // Not heading.set(): that writes HTML, and a name is any text.
        section.heading.$manipulatorTarget[0].textContent = slots.heading(i, section.name.get());
        var question = slots.isNew(i) ? REMOVE_ASK_NEW : REMOVE_ASK;
        section.remove.set(asking === i ? question : REMOVE);
        section.remove.$manipulatorTarget[0].classList.toggle('primary', asking === i);
        renderRemoveNote(section, i);
      });
      var state = slots.addState();
      addNote.set(NOTES[state]);
      if (state === 'add') {
        addButton.show();
        addNote.hide();
      } else {
        addButton.hide();
        addNote.show();
      }
    }

    function renderRemoveNote(section, i) {
      if (asking !== i || slots.isNew(i)) {
        section.removeNote.hide();
        return;
      }
      // Not set() either, for the name.
      section.removeNote.$manipulatorTarget[0].textContent = 'Remove "' +
        slots.heading(i, section.name.get()) + '"? All its days go, also those of earlier ' +
        'years. After Save this can\'t be undone.';
      section.removeNote.show();
    }
  }

  // text: '' when the watch didn't send its habits. missingLines: what the text lacks.
  function showBackup(text, missingLines) {
    var missing = clayConfig.getItemById('BackupMissing');
    var copyButton = clayConfig.getItemById('CopyBackup');
    var note = clayConfig.getItemById('BackupNote');
    if (text === '') {
      clayConfig.getItemById('BackupAbout').hide();
      clayConfig.getItemById('BackupText').hide();
      missing.hide();
      copyButton.hide();
      note.set(NO_BACKUP);
      return;
    }
    var area = addTextArea('BackupText');
    area.readOnly = true;
    area.value = text;
    note.hide();
    if (missingLines.length === 0) missing.hide();
    else clayConfig.getItemById('BackupAbout').set(ABOUT_INCOMPLETE);
    showLines(missing, missingLines);

    copyButton.on('click', function () {
      area.focus();
      area.setSelectionRange(0, text.length);
      note.set(copySelection() ? 'Copied' : 'Hold the text to copy it.');
      note.show();
    });
  }

  // The page can't be opened again to tell what is wrong with a text, so it checks it itself.
  function showRestore() {
    var userData = clayConfig.meta.userData;
    var area = addTextArea('RestoreText');
    var note = clayConfig.getItemById('RestoreNote');
    var button = clayConfig.getItemById('Restore');
    var askNote = clayConfig.getItemById('RestoreAskNote');
    var checked = null; // the text, once it is one that can be put back
    var asking = false; // for the second tap
    // The page ends here, and without this the section touches the screen's edge.
    button.$element[0].parentNode.parentNode.style.paddingBottom = '.7rem';
    note.hide();
    if (userData.backup === '') clayConfig.getItemById('RestoreAbout').set(ABOUT_RESTORE_ONLY);

    area.addEventListener('input', function () {
      checked = null;
      asking = false;
      note.hide();
      render();
    });
    button.on('click', function () {
      if (checked === null) check();
      else if (asking) return sendBack(checked);
      else asking = true;
      render();
      if (asking) askNote.$element[0].scrollIntoView({ block: 'nearest' });
    });
    // As for Remove: a tap anywhere else takes the question back.
    document.addEventListener('click', function (event) {
      if (!asking || button.$element[0].contains(event.target)) return;
      asking = false;
      render();
    }, true);
    render();

    function check() {
      var text = area.value;
      var read = userData.readBackup(text);
      var lines = [];
      if (read.line) lines = ['Line ' + read.line + ': ' + read.error, 'Correct it, or paste another backup.'];
      else if (read.error) lines = [read.error];
      else if (read.backup.habits.length === 0) lines = ['This backup has no habits. Paste another one.'];
      else {
        lines = userData.describeBackup(read.backup, userData.missingLines(read.backup), today());
        checked = text;
      }
      showLines(note, lines);
      note.show();
    }

    function render() {
      button.set(checked === null ? CHECK : asking ? REPLACE_ASK : REPLACE);
      button.$manipulatorTarget[0].classList.toggle('primary', asking);
      if (asking) askNote.show();
      else askNote.hide();
    }
  }

  // In place of what the item showed. Not set(), which writes HTML: a line can hold what a pasted text has.
  function showLines(item, lines) {
    var target = item.$manipulatorTarget[0];
    target.textContent = '';
    lines.forEach(function (text, i) {
      var line = document.createElement('div');
      line.textContent = text;
      if (i > 0) line.style.marginTop = '.5rem'; // most take two lines on a phone
      target.appendChild(line);
    });
  }

  // Closes the page with the text as its answer, as Clay's Save does with the settings.
  function sendBack(text) {
    window.location.href = (window.returnTo || 'pebblejs://close#') +
      encodeURIComponent(JSON.stringify({ Import: text }));
  }

  // The day's number, on this phone.
  function today() {
    var now = new Date();
    return Date.UTC(now.getFullYear(), now.getMonth(), now.getDate()) / 86400000;
  }

  // Clay has none. A month's line fits the width of a phone.
  function addTextArea(id) {
    var area = document.createElement('textarea');
    area.rows = 12;
    area.wrap = 'off';
    area.style.cssText = 'display: block; width: 100%; box-sizing: border-box; padding: 8px; ' +
      'resize: none; border: 0; border-radius: 4px; background: #333; color: #fff; ' +
      'font: 11px/1.5 monospace; -webkit-user-select: text; user-select: text;';
    clayConfig.getItemById(id).$manipulatorTarget[0].appendChild(area);
    return area;
  }

  function copySelection() {
    try {
      return document.execCommand('copy');
    } catch (e) {
      return false;
    }
  }

  // The other half of settings.js, escapeName.
  function unescapeName(name) {
    return name.charAt(0) === '\u0001' ? decodeURIComponent(name.slice(1)) : name;
  }

  function findSections(count) {
    var sections = [];
    for (var i = 0; i < count; i++) {
      var heading = clayConfig.getItemById('Heading' + i);
      sections.push({
        element: heading.$element[0].parentNode,
        heading: heading,
        name: clayConfig.getItemByMessageKey('Name[' + i + ']'),
        remove: clayConfig.getItemById('Remove' + i),
        removeNote: clayConfig.getItemById('RemoveNote' + i)
      });
    }
    return sections;
  }
}

// What is in a backup, for the user to check before it replaces everything: a line for each thing.
// backup: what readBackup gives, with a habit in it. missingLines: what it lacks. today: a day's number.
function describeBackup(backup, missingLines, today) {
  var done = 0;
  var last = -1;
  backup.habits.forEach(function (habit) {
    habit.marks.split('').forEach(function (mark, i) {
      if (mark !== '1' && mark !== '2') return;
      done++;
      last = Math.max(last, habit.first + i);
    });
  });
  var lines = ['Backup of ' + dateOf(Date.parse(backup.made.slice(0, 10) + 'T00:00:00Z') / 86400000) +
    ': ' + many(backup.habits.length, 'habit') + ', ' +
    (done === 0 ? 'no days done.' : many(done, 'day') + ' done, the last on ' + dateOf(last) + '.')];
  lines = lines.concat(missingLines);
  if (last > today) lines.push('It has days after today.');
  return lines;

  function many(count, thing) {
    return count + ' ' + thing + (count === 1 ? '' : 's');
  }

  function dateOf(day) {
    var date = new Date(day * 86400000);
    var months = ['January', 'February', 'March', 'April', 'May', 'June', 'July', 'August', 'September',
      'October', 'November', 'December'];
    return date.getUTCDate() + ' ' + months[date.getUTCMonth()] + ' ' + date.getUTCFullYear();
  }
}

// The page's decisions, without the page. savedNames: the slots' names when the page opened.
// usedSlots: per slot, whether the watch may still hold a habit there (settings.js, usedSlots).
function createHabitSlots(savedNames, usedSlots) {
  var slots = savedNames.map(function (savedName, i) {
    var name = savedName.trim();
    return {
      name: name,
      shown: name !== '',
      // The watch keeps a slot's history when its name changes, so a new habit only goes where
      // there is none: not in a slot removed on this page, or removed but not yet on the watch.
      free: name === '' && !usedSlots[i]
    };
  });

  // Shows a free slot and returns its index, or -1. Below the last habit if there is one there.
  function add() {
    var lastShown = -1;
    var addable = [];
    slots.forEach(function (slot, i) {
      if (slot.shown) lastShown = i;
      if (isAddable(slot)) addable.push(i);
    });
    if (addable.length === 0) return -1;
    var below = addable.filter(function (i) { return i > lastShown; });
    var added = below.length > 0 ? below[0] : addable[0];
    slots[added].shown = true;
    return added;
  }

  function remove(i) {
    slots[i].shown = false;
  }

  // 'add', 'full' (every slot holds a habit) or 'saveFirst' (only removed slots are left).
  function addState() {
    if (slots.some(isAddable)) return 'add';
    return slots.every(function (slot) { return slot.shown; }) ? 'full' : 'saveFirst';
  }

  // Removed, or added without a name: ''. A habit whose name was emptied keeps its old one.
  function namesToSave(typedNames) {
    return slots.map(function (slot, i) {
      return slot.shown ? typedNames[i].trim() || slot.name : '';
    });
  }

  function heading(i, typedName) {
    return typedName.trim() || slots[i].name || 'New habit';
  }

  function isAddable(slot) {
    return slot.free && !slot.shown;
  }

  return {
    add: add,
    remove: remove,
    addState: addState,
    namesToSave: namesToSave,
    heading: heading,
    isShown: function (i) { return slots[i].shown; },
    isNew: function (i) { return slots[i].name === ''; }
  };
}

module.exports = {
  habitsPage: habitsPage,
  createHabitSlots: createHabitSlots,
  describeBackup: describeBackup
};
