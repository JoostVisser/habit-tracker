// The Clay settings page: every value on it, and the texts and buttons around them. One section per
// slot, "Add habit", how to use the app, the choices for the whole app, the backup, the field to put
// one back, and Save. Defaults are the seed habits; after the first save Clay shows the last saved
// values instead. habits-page.js puts it all in tabs and rows, hides the empty slots, fills in the
// backup's parts and handles the buttons. It finds them by their ids.

function buildConfig(seed, palette, nameMax) {
  var config = seed.map(function (habit, i) {
    return {
      type: 'section',
      items: [
        { type: 'heading', id: 'Heading' + i, defaultValue: 'Habit ' + (i + 1) },
        {
          type: 'input',
          messageKey: 'Name[' + i + ']',
          label: 'Name',
          defaultValue: habit.name,
          attributes: {
            maxlength: nameMax || 24,
            placeholder: 'Name of the habit',
            autocomplete: 'off',
            enterkeyhint: 'done'
          }
        },
        { type: 'text', id: 'NameNote' + i, defaultValue: 'Short names fit best on the watch.' },
        {
          type: 'radiogroup',
          messageKey: 'Color[' + i + ']',
          label: 'Colour',
          defaultValue: habit.color,
          options: palette.map(function (hue) {
            // A dot of that colour stands next to it (page-style.js).
            return { label: '<span class="unseen">' + capitalise(hue) + '</span>', value: hue };
          })
        },
        {
          type: 'radiogroup',
          messageKey: 'MaxLevel[' + i + ']',
          label: 'A day can be',
          defaultValue: String(habit.maxLevel),
          options: [
            { label: circles(['empty', 'full']) + 'Done', value: '1' },
            { label: circles(['empty', 'half', 'full']) + 'Half or fully done', value: '2' }
          ]
        },
        { type: 'text', id: 'StepsNote' + i, defaultValue: '' },
        { type: 'button', id: 'Remove' + i, defaultValue: 'Remove habit' },
        // Below the button, which then stays under the finger for the second tap.
        { type: 'text', id: 'RemoveNote' + i, defaultValue: '' }
      ]
    };
  });
  // A restore that is going on, alone on the page, or one that failed, at the top of the restore row.
  config.unshift({ type: 'text', id: 'TopNote', defaultValue: '' });
  config.push({ type: 'button', id: 'AddHabit', defaultValue: 'Add habit' });
  config.push({ type: 'text', id: 'AddNote', defaultValue: '' });
  config.push({
    type: 'section',
    items: [
      { type: 'heading', id: 'HelpHeading', defaultValue: 'How to use Habitz' },
      // The buttons and then touch, in short; all of it is under "Buttons" and "Touch" in docs/architecture.md.
      {
        type: 'text',
        id: 'HelpText',
        defaultValue: buttonList('In the list', [
          ['Up, Down', 'Choose a habit'],
          ['Select', 'Mark today'],
          ['Hold Select', 'Open the habit\'s month']
        ]) + buttonList('In the month', [
          ['Up, Down', 'Another month'],
          ['Select', 'Edit earlier days: Up and Down choose a day, Select marks it'],
          ['Back', 'One step back. Every change is saved at once']
        ]) + buttonList('Touch in the list', [
          ['Tap a habit', 'Choose it; tap again to mark today'],
          ['Hold a habit', 'Open its month'],
          ['Swipe up, down', 'Scroll the list'],
          ['Swipe right', 'Leave the app']
        ]) + buttonList('Touch in the month', [
          ['Tap a day', 'Choose it'],
          ['Then hold', 'Change the chosen day'],
          ['Swipe up, down', 'Another month'],
          ['Swipe right', 'Go back']
        ])
      }
    ]
  });
  config.push({ type: 'heading', id: 'WatchHeading', size: 3, defaultValue: 'Watch' });
  config.push({
    type: 'section',
    items: [
      {
        type: 'radiogroup',
        messageKey: 'Header',
        label: 'Header',
        defaultValue: '0',
        options: [
          { label: 'Dots', value: '0' },
          { label: 'None', value: '1' }
        ]
      },
      {
        type: 'radiogroup',
        messageKey: 'TextSize',
        label: 'Text size',
        defaultValue: '0',
        options: [
          { label: 'Auto', value: '0' },
          { label: 'Smaller', value: '1' },
          { label: 'Regular', value: '2' },
          { label: 'Larger', value: '3' }
        ]
      },
      { type: 'text', id: 'TextSizeNote', defaultValue: '' },
      {
        type: 'radiogroup',
        messageKey: 'WeekStart',
        label: 'Week starts on',
        defaultValue: '0',
        options: [
          { label: 'Monday', value: '0' },
          { label: 'Saturday', value: '5' },
          { label: 'Sunday', value: '6' }
        ]
      },
      {
        type: 'radiogroup',
        messageKey: 'ListDays',
        label: 'Days in the list',
        defaultValue: '0',
        options: [
          { label: 'Last 7 days', value: '0' },
          { label: 'This week', value: '1' }
        ]
      },
      { type: 'text', id: 'WeekStrip', defaultValue: '' },
      { type: 'text', id: 'WeekStripNote', defaultValue: 'Example, on a Tuesday' }
    ]
  });
  config.push({ type: 'heading', id: 'BackupsHeading', size: 3, defaultValue: 'Backup' });
  // These three without message keys: Clay would send and store the text.
  config.push({
    type: 'section',
    items: [
      { type: 'heading', id: 'BackupHeading', defaultValue: 'Make a backup' },
      {
        type: 'text',
        id: 'BackupAbout',
        defaultValue: 'All habits with all their days, as the watch has them now. Copy this text ' +
          'and keep it somewhere safe, such as a note or an e-mail to yourself.'
      },
      { type: 'text', id: 'BackupUnsaved', defaultValue: 'Your unsaved changes aren\'t in it.' },
      { type: 'text', id: 'BackupText', defaultValue: '' },
      { type: 'text', id: 'BackupMissing', defaultValue: '' },
      { type: 'button', id: 'CopyBackup', defaultValue: 'Copy backup' },
      { type: 'text', id: 'BackupNote', defaultValue: '' }
    ]
  });
  config.push({
    type: 'section',
    items: [
      { type: 'heading', id: 'SavedHeading', defaultValue: 'Saved backups' },
      {
        type: 'text',
        id: 'SavedAbout',
        defaultValue: 'Habitz saves a backup once a day, when you open it on your watch. They are on this ' +
          'phone only, and go when you remove Habitz.'
      },
      { type: 'text', id: 'NotSaved', defaultValue: '' }
    ].concat(savedCopy(0), savedCopy(1), { type: 'text', id: 'SavedText', defaultValue: '' })
  });
  config.push({
    type: 'section',
    items: [
      { type: 'heading', id: 'RestoreHeading', defaultValue: 'Restore a backup' },
      {
        type: 'text',
        id: 'RestoreAbout',
        defaultValue: 'Paste the text of a backup here. It replaces every habit and day on the watch. ' +
          'This can\'t be undone, so first copy the current backup above, and keep it in a note or an ' +
          'e-mail to yourself.'
      },
      { type: 'text', id: 'RestoreText', defaultValue: '' },
      { type: 'text', id: 'RestoreNote', defaultValue: '' },
      { type: 'text', id: 'RestoreUnsaved', defaultValue: '' },
      { type: 'button', id: 'Restore', defaultValue: 'Check backup' },
      // Below the button, as for Remove.
      { type: 'text', id: 'RestoreAskNote', defaultValue: 'This can\'t be undone.' }
    ]
  });
  config.push({ type: 'submit', id: 'Save', defaultValue: 'Save' });
  return config;
}

// The place of one saved backup; the page fills it or hides it.
function savedCopy(i) {
  return [
    { type: 'text', id: 'SavedCopy' + i, defaultValue: '' },
    { type: 'button', id: 'CopySaved' + i, defaultValue: 'Copy' },
    { type: 'button', id: 'RestoreSaved' + i, defaultValue: 'Restore' },
    { type: 'text', id: 'SavedNote' + i, defaultValue: '' }
  ];
}

// The steps of a day, for the eye only: the words after them say it.
function circles(kinds) {
  return '<span class="circles" aria-hidden="true">' + kinds.map(function (kind) {
    return '<b class="' + kind + '"></b>';
  }).join('') + '</span>';
}

// What each button, or each gesture, does on one of the app's screens.
function buttonList(title, buttons) {
  return '<h5>' + title + '</h5><dl>' + buttons.map(function (button) {
    return '<dt>' + button[0] + '</dt><dd>' + button[1] + '</dd>';
  }).join('') + '</dl>';
}

function capitalise(word) {
  return word.charAt(0).toUpperCase() + word.slice(1);
}

module.exports = { buildConfig: buildConfig };
