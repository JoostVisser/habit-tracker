// The stored model and its bytes (little-endian). Pure: no SDK imports; main.js does the I/O.
//
//   meta     8 B    version, font, anchor day (u16), slot mask, 3 × 0
//   h<slot>  7+n B  colour, maxLevel, carry (u16), longestBefore (u16), n, name (n ≤ 48, UTF-8)
//   d<slot>  92 B   368 two-bit levels: day d is at index d % 368
//
// The levels are a ring holding the 365 days up to the anchor (the newest day seen). Before a
// day leaves the window, carry (the run of done days ending just before the window) and
// longestBefore take it in, so streaks can be longer than the window.

import { currentStreak, longestStreak } from "./streaks.js";

export const SLOTS = 8;
export const WINDOW = 365;
export const NAME_BYTES = 48;
export const META_BYTES = 8;
export const DAYS_BYTES = 92;
const RING = DAYS_BYTES * 4;
const VERSION = 1;
const U16_MAX = 0xffff;

// habits[slot] is null (empty) or {name, color, maxLevel, carry, longestBefore, days}.
export const emptyModel = (anchor) => {
	return { font: 0, anchor, habits: new Array(SLOTS).fill(null) };
};

export const newHabit = (name, color, maxLevel) => {
	return { name, color, maxLevel, carry: 0, longestBefore: 0, days: new Uint8Array(DAYS_BYTES) };
};

// The stored level of a day, uncapped; 0 outside the window.
export const levelAt = (model, habit, day) => {
	return day > model.anchor || day <= model.anchor - WINDOW ? 0 : ringGet(habit.days, day);
};

// The level as shown: maxLevel may have been lowered since it was stored.
export const cappedLevel = (model, habit, day) => {
	return Math.min(levelAt(model, habit, day), habit.maxLevel);
};

// Writes a level. A day outside the window can't be stored: returns false.
export const setLevel = (model, habit, day, level) => {
	if (day > model.anchor || day <= model.anchor - WINDOW) return false;
	ringSet(habit.days, day, level);
	return true;
};

// Moves the window up to `today`. Returns false when nothing changed; when the clock went back
// the anchor stays, so nothing is lost.
export const advance = (model, today) => {
	const from = model.anchor;
	if (today <= from) return false;
	const last = Math.min(today, from + WINDOW);
	for (const habit of model.habits) {
		if (!habit) continue;
		for (let day = from + 1; day <= last; day++) {
			habit.carry = ringGet(habit.days, day - WINDOW) >= 1 ? Math.min(habit.carry + 1, U16_MAX) : 0;
			habit.longestBefore = Math.max(habit.longestBefore, habit.carry);
			ringSet(habit.days, day, 0);
		}
		if (today - from > WINDOW) {
			habit.days.fill(0);
			habit.carry = 0;
		}
	}
	model.anchor = today;
	return true;
};

export const currentStreakOf = (model, habit, today) => {
	return currentStreak((day) => levelAt(model, habit, day), firstDay(model), today, habit.carry);
};

export const longestStreakOf = (model, habit, today) => {
	return longestStreak((day) => levelAt(model, habit, day), firstDay(model), today, habit.carry, habit.longestBefore);
};

export const encodeMeta = (model) => {
	const bytes = new Uint8Array(META_BYTES);
	bytes[0] = VERSION;
	bytes[1] = model.font;
	putU16(bytes, 2, model.anchor);
	for (let slot = 0; slot < SLOTS; slot++) if (model.habits[slot]) bytes[4] |= 1 << slot;
	return bytes;
};

// {font, anchor, mask}, or null when the bytes aren't a version 1 meta record.
export const decodeMeta = (bytes) => {
	if (!bytes || bytes.length !== META_BYTES || bytes[0] !== VERSION) return null;
	return { font: bytes[1] <= 2 ? bytes[1] : 0, anchor: getU16(bytes, 2), mask: bytes[4] };
};

export const encodeHabit = (habit) => {
	const name = utf8Bytes(habit.name);
	const bytes = new Uint8Array(7 + name.length);
	bytes[0] = habit.color;
	bytes[1] = habit.maxLevel;
	putU16(bytes, 2, habit.carry);
	putU16(bytes, 4, habit.longestBefore);
	bytes[6] = name.length;
	bytes.set(name, 7);
	return bytes;
};

// The habit from its two records: null when the first is damaged, no levels when the second is.
export const decodeHabit = (bytes, days) => {
	if (!bytes || bytes.length < 8 || bytes.length !== 7 + bytes[6] || bytes[6] > NAME_BYTES) return null;
	const habit = newHabit(utf8String(bytes.subarray(7)), bytes[0], bytes[1] === 2 ? 2 : 1);
	habit.carry = getU16(bytes, 2);
	habit.longestBefore = getU16(bytes, 4);
	if (days?.length === DAYS_BYTES) habit.days = days;
	return habit;
};

// Cut to at most max UTF-8 bytes, never inside a character.
export const cutToBytes = (text, max) => {
	let bytes = 0;
	let end = 0;
	for (const char of text) {
		bytes += charBytes(char.codePointAt(0));
		if (bytes > max) break;
		end += char.length;
	}
	return text.slice(0, end);
};

const firstDay = (model) => {
	return model.anchor - WINDOW + 1;
};

const ringGet = (days, day) => {
	const i = day % RING;
	return (days[i >> 2] >> (2 * (i & 3))) & 3;
};

const ringSet = (days, day, level) => {
	const i = day % RING;
	const shift = 2 * (i & 3);
	days[i >> 2] = (days[i >> 2] & ~(3 << shift)) | (level << shift);
};

const putU16 = (bytes, at, value) => {
	bytes[at] = value & 0xff;
	bytes[at + 1] = value >> 8;
};

const getU16 = (bytes, at) => {
	return bytes[at] | (bytes[at + 1] << 8);
};

// The watch has no TextEncoder or TextDecoder.
const utf8Bytes = (text) => {
	const out = [];
	for (const char of text) {
		const c = char.codePointAt(0);
		if (c < 0x80) out.push(c);
		else if (c < 0x800) out.push(0xc0 | (c >> 6), 0x80 | (c & 63));
		else if (c < 0x10000) out.push(0xe0 | (c >> 12), 0x80 | ((c >> 6) & 63), 0x80 | (c & 63));
		else out.push(0xf0 | (c >> 18), 0x80 | ((c >> 12) & 63), 0x80 | ((c >> 6) & 63), 0x80 | (c & 63));
	}
	return out;
};

const utf8String = (bytes) => {
	let out = "";
	for (let i = 0; i < bytes.length; ) {
		const n = charLength(bytes[i]);
		let c = n === 1 ? bytes[i] : bytes[i] & (0xff >> (n + 1));
		for (let k = 1; k < n; k++) c = (c << 6) | (bytes[i + k] & 63);
		out += c > 0x10ffff ? "?" : String.fromCodePoint(c); // a damaged byte
		i += n;
	}
	return out;
};

const charBytes = (code) => {
	return code < 0x80 ? 1 : code < 0x800 ? 2 : code < 0x10000 ? 3 : 4;
};

const charLength = (lead) => {
	return lead < 0x80 ? 1 : lead < 0xe0 ? 2 : lead < 0xf0 ? 3 : 4;
};
