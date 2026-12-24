// The Clay settings page: one section per slot, "Add habit", the header's choice, then Save. Defaults are the seed
// habits; after the first save Clay shows the last saved values instead. habits-page.js hides
// the empty slots and handles the buttons, which it finds by their ids.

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
      }
    ]
  });
  config.push({ type: 'submit', defaultValue: 'Save' });
  return config;
}

function capitalise(word) {
  return word.charAt(0).toUpperCase() + word.slice(1);
}

module.exports = { buildConfig: buildConfig };
