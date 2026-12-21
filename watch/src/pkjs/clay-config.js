// The Clay settings page: one section per slot, then Save. Defaults are the seed habits;
// after the first save Clay shows the last saved values instead.

function buildConfig(seed, palette, nameMax) {
  var config = seed.map(function (habit, i) {
    return {
      type: 'section',
      items: [
        { type: 'heading', defaultValue: 'Habit ' + (i + 1) },
        {
          type: 'input',
          messageKey: 'Name[' + i + ']',
          label: 'Name',
          defaultValue: habit.name,
          attributes: { maxlength: nameMax || 24, placeholder: 'Empty: no habit' }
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
        }
      ]
    };
  });
  config.push({ type: 'submit', defaultValue: 'Save' });
  return config;
}

function capitalise(word) {
  return word.charAt(0).toUpperCase() + word.slice(1);
}

module.exports = { buildConfig: buildConfig };
