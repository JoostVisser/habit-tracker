// The Clay settings page: one section per slot, "Add habit", the choices for the whole app,
// Save, then the backup and the field to put one back. Defaults are the seed habits; after the first
// save Clay shows the last saved values instead. habits-page.js hides the empty slots, fills in the
// backup's parts and handles the buttons, which it finds by their ids.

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
          attributes: { maxlength: nameMax || 24, placeholder: 'Name of the habit' }
        },
        {
          type: 'select',
          messageKey: 'Color[' + i + ']',
          label: 'Colour',
          defaultValue: habit.color,
          options: palette.map(function (hue) {
            return { label: capitalise(hue), value: hue };
          })
        },
        {
          type: 'radiogroup',
          messageKey: 'MaxLevel[' + i + ']',
          label: 'Steps',
          defaultValue: String(habit.maxLevel),
          options: [
            { label: 'Done or not', value: '1' },
            { label: 'Half, then full', value: '2' }
          ]
        },
        { type: 'button', id: 'Remove' + i, defaultValue: 'Remove habit' },
        // Below the button, which then stays under the finger for the second tap.
        { type: 'text', id: 'RemoveNote' + i, defaultValue: '' }
      ]
    };
  });
  // For the page as a whole: a restore that failed, or one that is going on.
  config.unshift({ type: 'text', id: 'TopNote', defaultValue: '' });
  config.push({ type: 'button', id: 'AddHabit', defaultValue: 'Add habit' });
  config.push({ type: 'text', id: 'AddNote', defaultValue: '' });
  config.push({
    type: 'section',
    items: [
      {
        type: 'radiogroup',
        messageKey: 'Header',
        label: 'Header',
        defaultValue: '0',
        options: [
          { label: 'Dots, one per habit', value: '0' },
          { label: 'Date', value: '1' }
        ]
      },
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
      }
    ]
  });
  config.push({ type: 'submit', defaultValue: 'Save' });
  // Below Save, as it isn't a setting. Without message keys: Clay would send and store the text.
  config.push({
    type: 'section',
    items: [
      { type: 'heading', id: 'BackupHeading', defaultValue: 'Backup' },
      {
        type: 'text',
        id: 'BackupAbout',
        defaultValue: 'All habits with all their days, as the watch has them now. Copy this text ' +
          'and keep it somewhere safe, such as a note or an e-mail to yourself.'
      },
      { type: 'text', id: 'BackupText', defaultValue: '' },
      { type: 'text', id: 'BackupMissing', defaultValue: '' },
      { type: 'button', id: 'CopyBackup', defaultValue: 'Copy backup' },
      { type: 'text', id: 'BackupNote', defaultValue: '' }
    ]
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
      { type: 'button', id: 'Restore', defaultValue: 'Check backup' },
      // Below the button, as for Remove.
      { type: 'text', id: 'RestoreAskNote', defaultValue: 'This can\'t be undone.' }
    ]
  });
  return config;
}

function capitalise(word) {
  return word.charAt(0).toUpperCase() + word.slice(1);
}

module.exports = { buildConfig: buildConfig };
