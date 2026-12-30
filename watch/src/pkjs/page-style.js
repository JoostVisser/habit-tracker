// How the settings page looks: tabs, rows and the Save bar of page-frame.js, and Clay's own fields and
// buttons in them, with Clay's capitals, font and fixed widths undone. "#main-form" (Clay's form) is in
// front of each rule to win from Clay's. No "$" in it, for the reason in habits-page.js. For old web
// views, no `gap` in a flex box, `inset`, `clamp`, `:has` or `:is`.

// The colour of each hue name of ADR 0008 on the page.
var HUES = {
  red: '#e65c6c',
  orange: '#f27a55',
  yellow: '#f3e583',
  green: '#7fcf6e',
  teal: '#4fb3a7',
  blue: '#6fb9e8',
  purple: '#a496ec',
  pink: '#ec8fbb'
};

var FRAME = [
  'html, html.platform-ios, html.platform-android { height: 100%; font-size: 16px; }',
  'body { height: 100%; margin: 0; padding: 0; overflow: hidden; background: #1d1d1d; }',
  '#main-form { display: flex; flex-direction: column; height: 100%; color: #f4f4f4;',
  '  font: 16px/1.5 system-ui, Roboto, sans-serif; letter-spacing: normal; }',
  // No press effect: a phone shows it a moment longer than the tap, so a row that opens, or a button that
  // changes, would take its new colour in two steps. Only Save has one (below), as it stays the same.
  '#main-form, #main-form button, #main-form label { -webkit-tap-highlight-color: transparent; }',
  '#main-form label:active { background: none; }',
  '#main-form .middle { flex: 1 1 0%; min-height: 0; overflow-y: auto; overflow-x: hidden;',
  '  overscroll-behavior: contain; overflow-anchor: none; padding: 16px 12px 24px;',
  '  -webkit-overflow-scrolling: touch; }',
  '#main-form .component { padding: 0; }',
  '#main-form .unseen { position: absolute; width: 1px; height: 1px; overflow: hidden;',
  '  clip: rect(0, 0, 0, 0); white-space: nowrap; }',

  // Both bars show the body's colour, with a line where the page scrolls under them.
  '#main-form .tabs { flex: none; display: flex; box-shadow: inset 0 -1px #4a4a4a; }',
  '#main-form .tabs button { flex: 1 1 0%; min-height: 50px; border-radius: 0; background: none;',
  '  color: #bdbdbd; border-bottom: 3px solid transparent; }',
  '#main-form .tabs button[aria-selected="true"] { color: #fff; border-color: #ff6a33; }',
  '#main-form .dot { display: inline-block; width: 8px; height: 8px; margin-left: 7px;',
  '  border-radius: 50%; background: #ff6a33; vertical-align: middle; }',

  '#main-form .save-bar { flex: none; display: flex; align-items: center;',
  '  padding: 10px 12px; box-shadow: inset 0 1px #4a4a4a; }',
  '#main-form .status { flex: 1 1 0%; margin-right: 12px; font-size: 15px; color: #bdbdbd; }',
  '#main-form .save-bar .component { flex: 0 0 44%; }',
  '#main-form .save-bar button { background: #ff6a33; color: #1a0800; font-weight: 700; }',
  '#main-form .save-bar button:active { opacity: .8; }',

  '#main-form h3 { position: static; margin: 22px 4px 10px; font: inherit; font-size: 17px;',
  '  font-weight: 600; letter-spacing: normal; text-transform: none; }',
  '#main-form .component:first-child h3 { margin-top: 2px; }',
  '#main-form .card { margin-bottom: 12px; padding: 14px; border-radius: 8px; background: #2e2e2e; }',
  '#main-form .row { margin-bottom: 8px; border-radius: 8px; background: #2e2e2e; overflow: hidden; }',
  '#main-form .row h4 { position: static; font: inherit; letter-spacing: normal; text-transform: none; }',
  '#main-form .row h4 button { position: relative; padding: 0 40px 0 14px; min-height: 48px;',
  '  border-radius: 0; background: none; text-align: left; }',
  '#main-form .title { display: block; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }',
  '#main-form .note { margin-left: 10px; font-size: 14px; font-weight: 400; color: #ffb59c; }',
  '#main-form .arrow { position: absolute; right: 16px; top: 50%; width: 9px; height: 9px;',
  '  margin-top: -7px; border: solid currentColor; border-width: 0 2px 2px 0; transform: rotate(45deg); }',
  '#main-form [aria-expanded="true"] .arrow { margin-top: -2px; transform: rotate(225deg); }',
  '#main-form .panel { padding: 2px 14px 14px; }'
];

var HABITS = [
  '#main-form .habit { --hue: #bdbdbd; }', // of one that can't be read; the others get a hue's below
  '#main-form .habit { border: 2px solid var(--hue); background: none; }',
  '#main-form .habit .arrow { color: var(--hue); }',
  '#main-form .habit [aria-expanded="true"] { background: var(--hue); color: #111; }',
  '#main-form .habit [aria-expanded="true"] .arrow, #main-form .habit [aria-expanded="true"] .note { color: #111; }',
  '#main-form .habit .panel { padding-top: 14px; background: #2e2e2e; }',
  '#main-form .add button { min-height: 48px; border: 2px dashed #8a8a8a; background: none; }',
  '#main-form .hint p { margin: 8px 0 0; font-size: 14px; line-height: 1.4; color: #bdbdbd; }',
  '#main-form .add-note p { margin-bottom: 14px; }',
  '#main-form .component-text, #main-form .component-button { scroll-margin-bottom: 14px; }',
  '#main-form .warn p { color: #ffb59c; }',
  '#main-form .help { margin-top: 22px; }',
  '#main-form .help p { margin: 0; }',
  '#main-form h5 { margin: 0 0 6px; font: inherit; font-size: 15px; font-weight: 600; }',
  '#main-form .first { margin: 0 0 6px; font-size: 15px; line-height: 1.4; }',
  '#main-form dl { display: grid; grid-template-columns: 4.6em 1fr; grid-gap: 6px 16px; margin: 0 0 18px;',
  '  font-size: 15px; line-height: 1.4; }',
  '#main-form dl:last-child { margin-bottom: 0; }',
  '#main-form dt { color: #bdbdbd; }',
  '#main-form dd { margin: 0; }'
];

// The example below "Days in the list", as the watch draws the days.
var STRIP = [
  '#main-form .strip { display: flex; justify-content: space-between; margin: 12px 0 0;',
  '  padding: 12px 18px 8px; border-radius: 8px; background: #a496ec; color: #111; text-align: center;',
  '  font-size: 13px; font-weight: 700; }',
  '#main-form .day { width: 22px; }',
  '#main-form .mark { display: flex; align-items: center; justify-content: center; height: 22px; }',
  '#main-form .mark b { box-sizing: border-box; width: 14px; height: 14px; border: 2px solid #111;',
  '  border-radius: 50%; }',
  '#main-form .on .mark b { background: #111; }',
  '#main-form .today .mark b { width: 20px; height: 20px; }',
  '#main-form .later .mark b { width: 5px; height: 5px; border: 0; background: #111; }',
  '#main-form .day u { display: block; height: 3px; margin-top: 1px; }',
  '#main-form .today u { background: #111; }'
];

var FIELDS = [
  '#main-form p { margin: 0 0 12px; }',
  '#main-form button { display: block; position: static; box-sizing: border-box; width: 100%;',
  '  min-width: 0; min-height: 44px; margin: 0; padding: 8px 12px; border: 0; border-radius: 8px;',
  '  background: #595959; color: #fff; font: inherit; font-weight: 600; letter-spacing: normal;',
  '  text-transform: none; }',
  '#main-form button.primary { background: #ff6a33; color: #1a0800; }',
  '#main-form .field { margin-top: 16px; }',
  '#main-form .field:first-child { margin-top: 0; }',
  '#main-form label { padding: 0; }',
  '#main-form .component-input .label, #main-form .component-radio > .label { display: block;',
  '  margin: 0 0 6px; padding: 0; font-size: 15px; color: #bdbdbd; }',
  '#main-form .component-input .input { display: block; max-width: none; margin: 0; }',
  '#main-form .component-input input, #main-form textarea { display: block; box-sizing: border-box;',
  '  width: 100%; min-height: 48px; padding: 11px 12px; border: 1px solid #8a8a8a; border-radius: 6px;',
  '  background: #1f1f1f; color: #f4f4f4; font: inherit; }',
  // Two rules: a view that doesn't know one of the names drops the whole rule.
  '#main-form input::-webkit-input-placeholder { color: #a4a4a4; }',
  '#main-form input::placeholder { color: #a4a4a4; }',
  '#main-form textarea { margin: 0 0 12px; resize: none; font: 11px/1.5 monospace;',
  '  -webkit-user-select: text; user-select: text; }',

  // A saved backup: when it was made and what it is, then its two buttons beside each other.
  '#main-form .copy p { margin: 18px 0 8px; font-weight: 600; }',
  '#main-form .copy div + div { font-size: 14px; font-weight: 400; color: #bdbdbd; }',
  '#main-form .pair { display: flex; }',
  '#main-form .pair .component { flex: 1 1 0%; min-width: 0; }',
  '#main-form .pair .component + .component { margin-left: 8px; }',

  // A radio group is a row of dots or of segments. The radio buttons are there, but not seen: the <i>
  // that Clay puts after each one shows whether it is chosen, and has the focus.
  '#main-form .radio-group { padding: 0; }',
  '#main-form .radio-group label { position: relative; min-width: 0; min-height: 44px;',
  '  justify-content: center; text-align: center; }',
  '#main-form .radio-group i { box-sizing: border-box; border: 0; }',
  '#main-form .radio-group input:checked + i:after { display: none; }',
  '#main-form .dots .radio-group { display: grid; grid-template-columns: repeat(8, minmax(0, 1fr));',
  '  grid-gap: 2px; }',
  '#main-form .dots i { width: 28px; height: 28px; border-radius: 50%; }',
  '#main-form .dots input:checked + i { box-shadow: 0 0 0 3px #2e2e2e, 0 0 0 6px #fff; }',
  '#main-form .segments .radio-group { display: flex; padding: 3px; border: 1px solid #8a8a8a;',
  '  border-radius: 8px; background: #1f1f1f; }',
  '#main-form .segments label { flex: 1 1 0%; }',
  '#main-form .segments label .label { position: relative; z-index: 1; padding: 4px; font-size: 15px;',
  '  line-height: 1.2; color: #bdbdbd; }',
  '#main-form .segments label.on .label { color: #fff; font-weight: 600; }',
  '#main-form .segments i { position: absolute; top: 0; right: 0; bottom: 0; left: 0; width: auto;',
  '  height: auto; border-radius: 6px; }',
  '#main-form .segments input:checked + i { border: 1px solid #8a8a8a; background: #595959; }',

  // The circles of "Done" and "Half or fully done", as the watch draws them.
  '#main-form .circles { display: block; height: 14px; margin: 4px 0 3px; }',
  '#main-form .circles b { display: inline-block; box-sizing: border-box; width: 14px; height: 14px;',
  '  margin: 0 3px; border: 2px solid var(--hue); border-radius: 50%; vertical-align: top; }',
  '#main-form .circles .full { background: var(--hue); }',
  '#main-form .circles .half { background: linear-gradient(90deg, var(--hue) 50%, transparent 50%); }',

  // Last, to win from the rules above. A view without :focus-visible also shows the ring after a tap.
  '#main-form :focus, #main-form .radio-group input:focus + i { outline: 3px solid #fff; outline-offset: -3px; }',
  '#main-form .dots input:focus + i { outline-offset: 7px; }',
  '#main-form .save-bar button:focus, #main-form .habit [aria-expanded="true"]:focus,',
  '#main-form button.primary:focus { outline-color: #111; }',
  '#main-form :focus:not(:focus-visible),',
  '#main-form .radio-group input:focus:not(:focus-visible) + i { outline: none; }'
];

module.exports = {
  HUES: HUES,
  PAGE_CSS: FRAME.concat(FIELDS, HABITS, STRIP, hueRules()).join('\n')
};

function hueRules() {
  return Object.keys(HUES).map(function (name) {
    return '#main-form .hue-' + name + ' { --hue: ' + HUES[name] + '; } ' +
      '#main-form .dots input[value="' + name + '"] + i { background: ' + HUES[name] + '; }';
  });
}
