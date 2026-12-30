// The settings page's own script: puts Clay's items in the tabs "Habits" and "Settings", a row per
// habit, with only the slots that hold one, "Add habit" and "Remove habit", tells of unsaved
// changes, shows an example of the week settings, the backup's text, the backups that the phone saved,
// and the field to put one back.
// The functions are copied into the page with toString() (habitsPage as Clay's custom function, the
// others, page-frame.js's and backup-text.js's readBackup and missingLines through
// clay.meta.userData), so none may use anything from outside itself. ES5, and no "$" followed by
// "$", "&", "`" or a quote: Clay inserts the source with String.replace. Clay's own set() gives no
// event: call update() after it.

// Runs in the page, with the ClayConfig as `this`.
function habitsPage() {
  var clayConfig = this;
  var REMOVE = 'Remove habit';
  var REMOVE_ASK = 'Remove, with its history?';
  var REMOVE_ASK_NEW = 'Remove this new habit?';
  var NAME_NOTE = 'Short names fit best on the watch.';
  var NAMELESS = 'Give this habit a name.';
  var UNREADABLE = 'The watch can\'t read this habit. Close Habity on your watch, open it again, then reopen this ' +
    'page. If that doesn\'t help, restore a backup or remove the habit.';
  var STEPS_NOTES = {
    1: 'Press Select once when it\'s done.',
    2: 'Press Select once for half, twice for full. Half counts for the streak.'
  };
  // The most habits that are whole on the watch's screen at once (metrics.c), below the dots or without a header.
  // By text size: Smaller, Regular, Larger. The Round 2's also count for a watch that isn't known: the smaller ones.
  var FIT_ROUND_2 = { dots: { 1: 5, 2: 4, 3: 3 }, none: { 1: 6, 2: 5, 3: 4 } };
  var FIT_TIME_2 = { dots: { 1: 6, 2: 5, 3: 4 }, none: { 1: 7, 2: 6, 3: 5 } };
  var NOTES = {
    add: '',
    full: 'Ten habits is the most.',
    saveFirst: 'To add another habit, save first: the place of a removed habit is free once ' +
      'the watch has the change.'
  };
  var ABOUT_INCOMPLETE = 'The habits and days that the watch could read and save. Copy this text ' +
    'and keep it somewhere safe, such as a note or an e-mail to yourself.';
  var NO_BACKUP = 'The watch didn\'t send the backup in time. Close this page and open it again.';
  var NO_ANSWER = 'Your watch didn\'t answer. Close Habity on your watch and open it again, then reopen this page.';
  var RESTORING = 'A backup is being restored. Close this page and open it again in a moment.';
  var RESTORE_FAILED = {
    late: 'The last restore didn\'t reach the watch. Nothing was changed. Restore the backup again to retry.',
    refused: 'The last restore failed. Nothing was changed. Restore the backup again to retry.'
  };
  var NO_COPIES = 'There are no saved backups yet. One is made once a day, when you open Habity on your ' +
    'watch with the phone connected.';
  var NOT_SAVED = 'Today\'s backup isn\'t saved. Habity tries again the next time you open it on your watch.';
  var COPY_BY_HAND = ' To keep one now, use "Copy backup" under "Make a backup".';
  var ABOUT_RESTORE_ONLY = 'Paste the text of a backup here. It replaces every habit and day on the ' +
    'watch. This can\'t be undone.'; // without a current backup to copy first
  var CHANGES_LOST = 'Your unsaved changes will be lost.';
  var CHECK = 'Check backup';
  var REPLACE = 'Replace everything on the watch';
  var REPLACE_ASK = 'Replace all habits and days?';

  clayConfig.on(clayConfig.EVENTS.AFTER_BUILD, function () {
    var userData = clayConfig.meta.userData;
    if (userData.restoring) return showOnly(clayConfig.getItemById('TopNote'), RESTORING);
    addStyle(userData.css);
    var watch = userData.habits === ''
      ? { values: {}, used: [], unreadable: [] }
      : JSON.parse(decodeURIComponent(userData.habits));
    Object.keys(watch.values).forEach(function (key) {
      clayConfig.getItemByMessageKey(key).set(watch.values[key]);
    });
    var sections = findSections();
    var frame = createFrame(sections);
    var habits = showHabits(watch, sections, frame, update);
    var backup = showBackup(decodeURIComponent(userData.backup), userData.backupMissing, frame.backupRow);
    var restore = showRestore(frame.restoreRow, update);
    showNotSaved(userData.notSavedToday, userData.backup !== '', frame.savedRow);
    showCopies(userData.copies, restore.fill);
    var changesOf = userData.createChanges(state());
    document.addEventListener('input', update, true);
    document.addEventListener('change', update, true);
    document.addEventListener('keydown', keepFromSaving, true);
    update();
    // Only with a saved backup and no habit on the page; it stays as it is after that.
    var hasHabit = sections.some(function (section) { return !section.element.classList.contains('hide'); });
    if (hasHabit || userData.copies.length === 0) clayConfig.getItemById('HadNote').hide();
    if (userData.habits === '') showNoAnswer(frame);
    else showTopNote(RESTORE_FAILED[userData.restoreFailed], frame); // last: it scrolls

    // What the page shows, from its values: after each change of one.
    function update() {
      habits.render();
      markChosen();
      tellTextSize();
      drawWeekStrip();
      var changes = changesOf(state());
      var unsaved = changes.habits || changes.settings;
      frame.showUnsaved([changes.habits, changes.settings]);
      backup.render(unsaved);
      restore.render(unsaved);
    }

    function state() {
      return { habits: habits.state(), settings: settingsState() };
    }
  });

  function showOnly(item, text) {
    var element = item.$element[0];
    [].forEach.call(element.parentNode.children, function (child) {
      child.classList.toggle('hide', child !== element);
    });
    item.set(text);
  }

  // Without the watch's habits and settings only its saved backups are left, and putting one back.
  function showNoAnswer(frame) {
    var note = clayConfig.getItemById('TopNote');
    var backups = elementOf('BackupsHeading');
    var root = clayConfig.$rootContainer[0];
    [root.querySelector('.tabs'), root.querySelector('.save-bar'), elementOf('WatchHeading'),
      clayConfig.getItemByMessageKey('Header').$element[0].parentNode, elementOf('BackupHeading').parentNode
    ].forEach(function (element) { element.classList.add('hide'); });
    backups.parentNode.insertBefore(note.$element[0], backups);
    note.set(NO_ANSWER);
    note.show();
    frame.showTab(1);
  }

  function addStyle(css) {
    var style = document.createElement('style');
    style.appendChild(document.createTextNode(css));
    document.head.appendChild(style); // after Clay's
  }

  // The tabs, and a row for each habit, for the help, for the backup, for the saved ones and for putting one back.
  function createFrame(sections) {
    var header = clayConfig.getItemByMessageKey('Header').$element[0];
    var watch = header.parentNode;
    var backup = elementOf('BackupHeading').parentNode;
    var saved = elementOf('SavedHeading').parentNode;
    var restore = elementOf('RestoreHeading').parentNode;
    var help = elementOf('HelpHeading').parentNode;
    restore.insertBefore(elementOf('TopNote'), elementOf('RestoreAbout'));
    var habitElements = sections.map(function (section) { return section.element; });
    var frame = clayConfig.meta.userData.createFrame(document, clayConfig.$rootContainer[0], [
      {
        title: 'Habits',
        elements: [elementOf('HadNote')].concat(habitElements, elementOf('AddHabit'), elementOf('AddNote'), help)
      },
      {
        title: 'Settings',
        elements: [elementOf('WatchHeading'), watch, elementOf('BackupsHeading'), backup, saved, restore]
      }
    ], elementOf('Save'));

    var habitRows = frame.createRows();
    sections.forEach(function (section) {
      section.element.classList.add('habit');
      section.row = habitRows.add(section.heading);
      showChoice(section.color, 'dots');
      showChoice(section.steps, 'segments');
      section.name.$element[0].classList.add('field');
      section.nameNote.$element[0].classList.add('hint');
      section.stepsNote.$element[0].classList.add('hint');
      section.remove.$element[0].classList.add('field');
      section.removeNote.$element[0].classList.add('hint');
    });
    frame.createRows().add(clayConfig.getItemById('HelpHeading')); // on its own: a habit stays open
    help.classList.add('help');
    var backupRows = frame.createRows();
    frame.backupRow = backupRows.add(clayConfig.getItemById('BackupHeading'));
    frame.savedRow = backupRows.add(clayConfig.getItemById('SavedHeading'));
    frame.restoreRow = backupRows.add(clayConfig.getItemById('RestoreHeading'));

    watch.classList.remove('section');
    watch.classList.add('card');
    ['Header', 'TextSize', 'WeekStart', 'ListDays'].forEach(function (key) {
      showChoice(clayConfig.getItemByMessageKey(key), 'segments');
    });
    elementOf('TextSizeNote').classList.add('hint');
    var strip = clayConfig.getItemById('WeekStrip').$manipulatorTarget[0];
    strip.classList.add('strip');
    strip.setAttribute('role', 'img');
    var stripNote = elementOf('WeekStripNote');
    stripNote.classList.add('hint');
    stripNote.setAttribute('aria-hidden', 'true'); // the strip's label says which day
    ['TopNote', 'BackupUnsaved', 'NotSaved', 'RestoreUnsaved'].forEach(function (id) {
      elementOf(id).classList.add('warn');
    });
    elementOf('HadNote').classList.add('hint', 'add-note');
    elementOf('AddHabit').classList.add('add');
    elementOf('RestoreAskNote').classList.add('hint');
    return frame;
  }

  // A radio group as a row of 'dots' or 'segments' (page-style.js).
  function showChoice(item, look) {
    var group = item.$element[0].querySelector('.radio-group');
    group.setAttribute('role', 'radiogroup');
    group.setAttribute('aria-label', item.config.label);
    item.$element[0].classList.add('field');
    item.$element[0].classList.add(look);
  }

  function markChosen() {
    [].forEach.call(clayConfig.$rootContainer[0].querySelectorAll('.segments'), function (choice) {
      [].forEach.call(choice.querySelectorAll('label'), function (label) {
        label.classList.toggle('on', label.querySelector('input').checked);
      });
    });
  }

  function tellTextSize() {
    var size = clayConfig.getItemByMessageKey('TextSize').get();
    var fits = clayConfig.meta.userData.watch === 'emery' ? FIT_TIME_2 : FIT_ROUND_2;
    var fit = clayConfig.getItemByMessageKey('Header').get() === '0' ? fits.dots : fits.none;
    clayConfig.getItemById('TextSizeNote').set(size === '0' ? 'Follows your watch\'s own Text Size.' :
      'Up to ' + fit[size] + ' habits on the screen.');
  }

  function drawWeekStrip() {
    var strip = clayConfig.getItemById('WeekStrip').$manipulatorTarget[0];
    var values = settingsState();
    var week = values.ListDays === '1' ? ', from ' + chosenLabel('WeekStart') : '';
    strip.setAttribute('aria-label', 'How the list shows the days on a Tuesday: ' + chosenLabel('ListDays') + week);
    strip.textContent = '';
    clayConfig.meta.userData.weekStrip(values.WeekStart, values.ListDays).forEach(function (day) {
      var element = document.createElement('span');
      var mark = document.createElement('span');
      var letter = document.createElement('span');
      element.className = 'day ' + day.kind;
      mark.className = 'mark';
      mark.appendChild(document.createElement('b'));
      letter.textContent = day.letter;
      element.appendChild(mark);
      element.appendChild(letter);
      element.appendChild(document.createElement('u')); // the bar under today
      strip.appendChild(element);
    });
  }

  // The words on the chosen button of a setting, '' when none is.
  function chosenLabel(key) {
    var item = clayConfig.getItemByMessageKey(key);
    var chosen = item.config.options.filter(function (option) { return option.value === item.get(); })[0];
    return chosen ? chosen.label : '';
  }

  // Enter in a field, or on a radio button, is a Save to a browser. Here it only closes the keyboard.
  // While it picks a word it has another keyCode.
  function keepFromSaving(event) {
    if (event.keyCode !== 13 || event.target.tagName !== 'INPUT') return;
    event.preventDefault();
    if (event.target.type !== 'radio') event.target.blur();
  }

  function settingsState() {
    var values = {};
    ['Header', 'TextSize', 'WeekStart', 'ListDays'].forEach(function (key) {
      values[key] = clayConfig.getItemByMessageKey(key).get();
    });
    return values;
  }

  // text: why the last restore failed, if it did: the page then opens where a backup can be put back.
  function showTopNote(text, frame) {
    var note = clayConfig.getItemById('TopNote');
    if (!text) return note.hide();
    note.set(text);
    frame.showTab(1);
    frame.restoreRow.show();
  }

  // Returns what the page needs of them: {render, state}. watch: index.js, shownHabits. update: to call after a
  // change made here.
  function showHabits(watch, sections, frame, update) {
    var userData = clayConfig.meta.userData;
    sections.forEach(function (section, i) {
      var note = section.nameNote.$manipulatorTarget[0];
      note.id = 'name-note-' + i;
      nameField(section).setAttribute('aria-describedby', note.id);
    });
    var slots = userData.createHabitSlots(typedNames(), watch.used, watch.unreadable, userData.leaveOut);
    var addButton = clayConfig.getItemById('AddHabit');
    var addNote = clayConfig.getItemById('AddNote');
    var asking = -1; // the slot whose Remove button asks for the second tap
    var nameless = -1; // the slot that kept Save from going on
    addNote.$manipulatorTarget[0].setAttribute('tabindex', '-1'); // for focusBelow

    watch.unreadable.forEach(function (i) {
      var section = sections[i];
      section.row.addNote('Can\'t be read'); // its title stays "Habit 3"
      [section.name, section.color, section.steps, section.stepsNote].forEach(function (item) { item.hide(); });
      section.nameNote.set(UNREADABLE);
    });

    sections.forEach(function (section, i) {
      section.remove.on('click', function () {
        if (asking === i) {
          slots.remove(i);
          if (nameless === i) nameless = -1; // Add can give the same slot again
          asking = -1;
          section.row.close();
          update();
          focusBelow(i);
          return;
        }
        asking = i;
        update();
        if (!slots.isNew(i)) bringIntoView(section.removeNote);
      });
    });

    addButton.on('click', function () {
      var i = slots.add();
      if (i < 0) return;
      // The slot can still have the values of a habit that was removed.
      sections[i].name.set('');
      sections[i].color.set(unusedColor(i));
      sections[i].steps.set('1');
      update();
      sections[i].row.show(nameField(sections[i]));
    });

    // A tap anywhere else takes the question back. Capture: before the buttons' own handlers.
    document.addEventListener('click', function (event) {
      if (asking < 0 || sections[asking].remove.$element[0].contains(event.target)) return;
      asking = -1;
      update();
    }, true);

    // Clay reads the fields and closes the page in its own submit handler on the form; capture runs
    // before it.
    document.addEventListener('submit', function (event) {
      nameless = slots.firstNameless(typedNames());
      if (nameless >= 0) {
        event.preventDefault();
        event.stopPropagation();
        update();
        frame.showTab(0);
        sections[nameless].row.show(nameField(sections[nameless]));
        return;
      }
      slots.namesToSave(typedNames()).forEach(function (name, i) {
        sections[i].name.set(name);
      });
    }, true);

    return { render: render, state: state };

    function typedNames() {
      return sections.map(function (section) {
        return section.name.get();
      });
    }

    function state() {
      return sections.map(function (section, i) {
        if (!slots.isShown(i)) return null;
        return { name: section.name.get(), color: section.color.get(), steps: section.steps.get() };
      });
    }

    // The first colour that no other habit has, or the first one of all.
    function unusedColor(added) {
      var colors = colorsOf(sections[added]);
      var unused = colors.filter(function (color) {
        return !sections.some(function (section, i) {
          return i !== added && slots.isShown(i) && section.color.get() === color;
        });
      });
      return unused[0] || colors[0];
    }

    // The next habit's row, or what stands below the last one.
    function focusBelow(removed) {
      var next = sections.filter(function (section, i) { return i > removed && slots.isShown(i); })[0];
      if (next) next.row.button.focus();
      else if (slots.addState() === 'add') addButton.$manipulatorTarget[0].focus();
      else addNote.$manipulatorTarget[0].focus();
    }

    function render() {
      if (nameless >= 0 && sections[nameless].name.get().trim() !== '') nameless = -1;
      sections.forEach(function (section, i) {
        section.element.classList.toggle('hide', !slots.isShown(i));
        var question = slots.isNew(i) ? REMOVE_ASK_NEW : REMOVE_ASK;
        section.remove.set(asking === i ? question : REMOVE);
        section.remove.$manipulatorTarget[0].classList.toggle('primary', asking === i);
        renderRemoveNote(section, i);
        if (slots.isUnreadable(i)) return;
        // Not heading.set(): that writes HTML, and a name is any text.
        section.row.title.textContent = slots.heading(i, section.name.get());
        colorsOf(section).forEach(function (color) {
          section.element.classList.toggle('hue-' + color, color === section.color.get());
        });
        section.nameNote.set(nameless === i ? NAMELESS : NAME_NOTE);
        section.nameNote.$element[0].classList.toggle('warn', nameless === i);
        nameField(section).setAttribute('aria-invalid', String(nameless === i));
        section.stepsNote.set(STEPS_NOTES[section.steps.get()]);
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

    function colorsOf(section) {
      return section.color.config.options.map(function (option) { return option.value; });
    }

    function nameField(section) {
      return section.name.$manipulatorTarget[0];
    }
  }

  // text: '' when the backup wasn't there in time. missingLines: what the text lacks. row: its row,
  // which says it in a word while it is closed. Returns {render}.
  function showBackup(text, missingLines, row) {
    var missing = clayConfig.getItemById('BackupMissing');
    var copyButton = clayConfig.getItemById('CopyBackup');
    var note = clayConfig.getItemById('BackupNote');
    var unsavedNote = clayConfig.getItemById('BackupUnsaved');
    if (text === '') {
      clayConfig.getItemById('BackupAbout').hide();
      clayConfig.getItemById('BackupText').hide();
      missing.hide();
      copyButton.hide();
      note.set(NO_BACKUP);
      unsavedNote.hide();
      row.addNote('Not available');
      return { render: function () {} };
    }
    var area = addTextArea('BackupText');
    area.readOnly = true;
    area.value = text;
    note.hide();
    if (missingLines.length === 0) missing.hide();
    else {
      clayConfig.getItemById('BackupAbout').set(ABOUT_INCOMPLETE);
      row.addNote('Incomplete');
    }
    showLines(missing, missingLines);

    copyButton.on('click', function () {
      note.set(copyAll(area) ? 'Copied' : 'Hold the text to copy it.');
      note.show();
      bringIntoView(note);
    });
    return { render: render };

    function render(unsaved) {
      if (unsaved) unsavedNote.show();
      else unsavedNote.hide();
    }
  }

  // Says that the phone has no backup of today, also in a word while the row is closed. canCopy: whether
  // "Make a backup" has one.
  function showNotSaved(notSavedToday, canCopy, row) {
    var item = clayConfig.getItemById('NotSaved');
    if (!notSavedToday) return item.hide();
    item.set(NOT_SAVED + (canCopy ? COPY_BY_HAND : ''));
    row.addNote('Not saved today');
  }

  // The backups that the phone saved: {title, kind, text: encoded} each, two at most. restoreText(text)
  // brings one to the restore row.
  function showCopies(copies, restoreText) {
    var holder = clayConfig.getItemById('SavedText');
    var area = addTextArea('SavedText'); // only for the copying, which needs one that shows
    var notes = [];
    area.readOnly = true;
    holder.$element[0].classList.add('field');
    holder.hide();
    if (copies.length === 0) clayConfig.getItemById('SavedAbout').set(NO_COPIES);
    for (var i = 0; i < 2; i++) showCopy(i);

    function showCopy(i) {
      var about = clayConfig.getItemById('SavedCopy' + i);
      var copyButton = clayConfig.getItemById('CopySaved' + i);
      var restoreButton = clayConfig.getItemById('RestoreSaved' + i);
      var note = clayConfig.getItemById('SavedNote' + i);
      var pair = document.createElement('div');
      notes.push(note);
      pair.className = 'pair';
      about.$element[0].parentNode.insertBefore(pair, copyButton.$element[0]);
      pair.appendChild(copyButton.$element[0]);
      pair.appendChild(restoreButton.$element[0]);
      about.$element[0].classList.add('copy');
      note.$element[0].classList.add('hint');
      note.hide();
      if (i >= copies.length) {
        [about, copyButton, restoreButton].forEach(function (item) { item.hide(); });
        return;
      }
      var region = addLiveRegion([note]);
      var copy = copies[i];
      var text = decodeURIComponent(copy.text);
      showLines(about, [copy.title, copy.kind]);
      copyButton.$manipulatorTarget[0].setAttribute('aria-label', 'Copy, ' + copy.title);
      restoreButton.$manipulatorTarget[0].setAttribute('aria-label', 'Restore, ' + copy.title);

      copyButton.on('click', function () {
        notes.forEach(function (other) { tell(other, []); }); // its own too: "Copied" is told every time
        region.parentNode.insertBefore(holder.$element[0], region.nextSibling);
        area.value = text;
        holder.show();
        var copied = copyAll(area);
        tell(note, [copied ? 'Copied' : 'Hold the text below to copy it.']);
        if (copied) {
          holder.hide();
          copyButton.$manipulatorTarget[0].focus();
        }
        bringIntoView(copied ? note : holder);
      });
      restoreButton.on('click', function () { restoreText(text); });
    }
  }

  // The page can't be opened again to tell what is wrong with a text, so it checks it itself.
  // row: its row. update: to call after a change made here. Returns {render, fill}; fill(text) opens the
  // row with this text, checked.
  function showRestore(row, update) {
    var userData = clayConfig.meta.userData;
    var area = addTextArea('RestoreText');
    var note = clayConfig.getItemById('RestoreNote');
    var button = clayConfig.getItemById('Restore');
    var askNote = clayConfig.getItemById('RestoreAskNote');
    var unsavedNote = clayConfig.getItemById('RestoreUnsaved');
    var result = []; // the lines of the last check, none once the text changes
    var checked = null; // the text, once it is one that can be put back
    var asking = false; // for the second tap
    note.hide();
    unsavedNote.hide();
    addLiveRegion([note, unsavedNote]);
    if (userData.backup === '') clayConfig.getItemById('RestoreAbout').set(ABOUT_RESTORE_ONLY);

    area.addEventListener('input', function () {
      forget();
      update();
    });
    button.on('click', function () {
      if (checked === null) check();
      else if (asking) return sendBack(checked);
      else asking = true;
      update();
      bringIntoView(asking ? askNote : button); // the Save bar hides what doesn't fit
    });
    // As for Remove: a tap anywhere else takes the question back.
    document.addEventListener('click', function (event) {
      if (!asking || button.$element[0].contains(event.target)) return;
      asking = false;
      update();
    }, true);
    return { render: render, fill: fill };

    // The row is open before the result is there, or a screen reader misses it.
    function fill(text) {
      forget();
      area.value = text; // gives no input event
      row.show(row.button);
      check();
      update();
      bringIntoView(button);
    }

    // What the last check found, and the question.
    function forget() {
      checked = null;
      asking = false;
      result = [];
    }

    function check() {
      var text = area.value;
      var read = userData.readBackup(text);
      if (read.line) result = ['Line ' + read.line + ': ' + read.error, 'Correct it, or paste another backup.'];
      else if (read.error) result = [read.error];
      else if (read.backup.habits.length === 0) result = ['This backup has no habits. Paste another one.'];
      else {
        result = userData.describeBackup(read.backup, userData.missingLines(read.backup), today());
        checked = text;
      }
    }

    function render(unsaved) {
      button.set(checked === null ? CHECK : asking ? REPLACE_ASK : REPLACE);
      button.$manipulatorTarget[0].classList.toggle('primary', asking);
      if (asking) askNote.show();
      else askNote.hide();
      tell(note, result);
      tell(unsavedNote, unsaved && checked !== null ? [CHANGES_LOST] : []);
    }
  }

  // Puts items that stand below each other in an element whose new text a screen reader says. It is there
  // from the start: one that comes with its text isn't always said. Returns the element.
  function addLiveRegion(items) {
    var region = document.createElement('div');
    var first = items[0].$element[0];
    region.setAttribute('role', 'status');
    region.setAttribute('aria-atomic', 'false'); // only the line that changed, not all of them again
    first.parentNode.insertBefore(region, first);
    items.forEach(function (item) { region.appendChild(item.$element[0]); });
    return region;
  }

  // The lines in an item of a live region, which is hidden without any. Written only when they change: a
  // screen reader says them each time.
  function tell(item, lines) {
    if (item.$manipulatorTarget[0].textContent === lines.join('')) return;
    if (lines.length > 0) item.show();
    else item.hide();
    showLines(item, lines);
  }

  // Only as far as it takes to see all of it.
  function bringIntoView(item) {
    item.$element[0].scrollIntoView({ block: 'nearest' });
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
    area.setAttribute('aria-label', 'Text of the backup');
    clayConfig.getItemById(id).$manipulatorTarget[0].appendChild(area);
    return area;
  }

  // Selects the whole text too, for when the page can't copy it.
  function copyAll(area) {
    area.focus();
    area.setSelectionRange(0, area.value.length);
    try {
      return document.execCommand('copy');
    } catch (e) {
      return false;
    }
  }

  function findSections() {
    var sections = [];
    for (var i = 0; clayConfig.getItemById('Heading' + i); i++) {
      sections.push({
        element: elementOf('Heading' + i).parentNode,
        heading: clayConfig.getItemById('Heading' + i),
        name: clayConfig.getItemByMessageKey('Name[' + i + ']'),
        nameNote: clayConfig.getItemById('NameNote' + i),
        color: clayConfig.getItemByMessageKey('Color[' + i + ']'),
        steps: clayConfig.getItemByMessageKey('MaxLevel[' + i + ']'),
        stepsNote: clayConfig.getItemById('StepsNote' + i),
        remove: clayConfig.getItemById('Remove' + i),
        removeNote: clayConfig.getItemById('RemoveNote' + i)
      });
    }
    return sections;
  }

  function elementOf(id) {
    return clayConfig.getItemById(id).$element[0];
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
// used: per slot, whether the watch has something there, also a habit that is only half removed.
// unreadable: the slots with a habit that the watch can't read. leaveOut: settings.js, LEAVE_OUT.
function createHabitSlots(savedNames, used, unreadable, leaveOut) {
  var slots = savedNames.map(function (savedName, i) {
    var name = isUnreadable(i) ? 'Habit ' + (i + 1) : savedName.trim();
    return {
      name: name,
      shown: name !== '',
      // The watch keeps a slot's history when its name changes, so a new habit only goes where
      // there is none: not in a slot removed on this page, or not yet or only half removed on the watch.
      free: !used[i]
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

  // The first habit without a name, also one that had a name, or -1.
  function firstNameless(typedNames) {
    return slots.map(function (slot, i) {
      return slot.shown && !isUnreadable(i) && typedNames[i].trim() === '';
    }).indexOf(true);
  }

  // '' for what is removed, also when the watch did only half of it.
  function namesToSave(typedNames) {
    return slots.map(function (slot, i) {
      if (slot.shown) return isUnreadable(i) ? leaveOut : typedNames[i].trim();
      return slot.free ? leaveOut : '';
    });
  }

  function heading(i, typedName) {
    return typedName.trim() || slots[i].name || 'New habit';
  }

  function isUnreadable(i) {
    return unreadable.indexOf(i) >= 0;
  }

  function isAddable(slot) {
    return slot.free && !slot.shown;
  }

  return {
    add: add,
    remove: remove,
    addState: addState,
    firstNameless: firstNameless,
    namesToSave: namesToSave,
    heading: heading,
    isShown: function (i) { return slots[i].shown; },
    isNew: function (i) { return slots[i].free; },
    isUnreadable: isUnreadable
  };
}

module.exports = {
  habitsPage: habitsPage,
  createHabitSlots: createHabitSlots,
  describeBackup: describeBackup
};
