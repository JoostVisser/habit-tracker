// The seed habits, and how a settings message changes the model. Pure: no SDK imports.
// The rules and key numbers are in docs/architecture.md, Settings; SEED and PALETTE match
// src/pkjs/settings.js (a test checks it).

import { SLOTS, NAME_BYTES, cutToBytes, emptyModel, newHabit, setLevel } from "./store.js";

// The hue names of ADR 0008; a habit's stored colour is the index.
export const PALETTE = ["red", "orange", "yellow", "green", "teal", "blue", "purple", "pink"];
export const UNKNOWN_COLOR = 255;

const NAME = 10000;
const COLOR = 10008;
const MAX_LEVEL = 10016;
const FORMAT = 10024;
const RESET = 10025;
const PROBE = 10026;

// week: the last seven days' levels, today last.
export const SEED = [
	{ name: "Read", color: "purple", maxLevel: 2, week: [2, 1, 2, 2, 0, 2, 1] },
	{ name: "Meditate", color: "teal", maxLevel: 2, week: [2, 2, 0, 1, 2, 2, 0] },
	{ name: "Stretch", color: "orange", maxLevel: 2, week: [0, 1, 1, 2, 2, 1, 0] },
	{ name: "Journal", color: "blue", maxLevel: 2, week: [2, 2, 2, 0, 1, 2, 0] },
	{ name: "No social media", color: "pink", maxLevel: 1, week: [1, 0, 1, 1, 1, 1, 1] },
	{ name: "Water", color: "yellow", maxLevel: 1, week: [1, 1, 1, 0, 1, 1, 1] },
	{ name: "", color: "red", maxLevel: 1 },
	{ name: "", color: "green", maxLevel: 1 }
];

export function seedModel(today) {
	const model = emptyModel(today);
	SEED.forEach(({ name, color, maxLevel, week }, slot) => {
		if (!name) return;
		const habit = newHabit(name, PALETTE.indexOf(color), maxLevel);
		week.forEach((level, i) => setLevel(model, habit, today - 6 + i, level));
		model.habits[slot] = habit;
	});
	return model;
}

// message: Map of key number → value. Returns
//   {format} when ignored (the wrong format, or "none"), else
//   {model, added, removed, changed, touched: slots to write, reset, probe}.
// model is a new one after a reset, else the given one, changed in place.
export function applySettings(model, message, today) {
	const format = message.get(FORMAT);
	if (Number(format) !== 1) return { format: format === undefined ? "none" : format };

	const result = { model, added: 0, removed: 0, changed: 0, touched: [], reset: false, probe: 0 };
	if (Number(message.get(RESET)) === 1) {
		result.reset = true;
		result.model = seedModel(today);
	}
	for (let slot = 0; slot < SLOTS; slot++) applySlot(result, message, slot);
	result.probe = Number(message.get(PROBE) ?? 0);
	return result;
}

// A slot changes as a whole: without its name, its colour and steps are ignored too.
function applySlot(result, message, slot) {
	const rawName = message.get(NAME + slot);
	if (rawName === undefined) return;
	const { habits } = result.model;
	const habit = habits[slot];
	const name = cleanName(rawName);

	if (name === "") {
		if (!habit) return;
		habits[slot] = null;
		result.removed++;
	} else if (!habit) {
		const color = colorIndex(message.get(COLOR + slot) ?? SEED[slot].color);
		habits[slot] = newHabit(name, color, clampMaxLevel(message.get(MAX_LEVEL + slot) ?? SEED[slot].maxLevel));
		result.added++;
	} else {
		const color = message.has(COLOR + slot) ? colorIndex(message.get(COLOR + slot)) : habit.color;
		const maxLevel = message.has(MAX_LEVEL + slot) ? clampMaxLevel(message.get(MAX_LEVEL + slot)) : habit.maxLevel;
		if (name === habit.name && color === habit.color && maxLevel === habit.maxLevel) return;
		habit.name = name;
		habit.color = color;
		habit.maxLevel = maxLevel;
		result.changed++;
	}
	result.touched.push(slot);
}

function cleanName(raw) {
	return cutToBytes(String(raw).trim(), NAME_BYTES);
}

function colorIndex(name) {
	const index = PALETTE.indexOf(name);
	return index < 0 ? UNKNOWN_COLOR : index;
}

function clampMaxLevel(raw) {
	return Number(raw) >= 2 ? 2 : 1;
}
