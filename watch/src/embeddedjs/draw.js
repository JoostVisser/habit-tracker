// Draws the list with Poco. The geometry is in layout.js; this module holds the fonts, the
// colours and the texts, all prepared per overview so that a frame only draws.

import { drawShape, nameWidthBeside, DAYS } from "./layout.js";
import { streakText } from "./overview.js";
import { dateLabel, dayLetter } from "./days.js";

const C = 130;
const DOTS_FROM = DAYS - 3; // a collapsed row shows the last three days

// Resource ids (resources/fonts/README.md), with how Pebble draws them: the capitals start
// `drop` px below drawText's y and are `cap` px high.
const NAME_FONTS = [
	{ regular: { id: 1, drop: 3, cap: 12 }, bold: { id: 2, drop: 3, cap: 13 } }, // Barlow
	{ regular: { id: 3, drop: 3, cap: 12 }, bold: { id: 4, drop: 3, cap: 13 } }, // Roboto Condensed
	{ regular: { id: 5, drop: 3, cap: 12 }, bold: { id: 6, drop: 4, cap: 12 } } // Atkinson Hyperlegible
];
const PIXEL_10 = { id: 8, drop: 2, cap: 7 };
const PIXEL_12 = { id: 9, drop: 3, cap: 8 };
const PIXEL_16 = { id: 10, drop: 4, cap: 10 };
const PIXEL_26 = { id: 11, drop: 6, cap: 16 };

// Pebble's palette per hue name (ADR 0008).
const SHADES = {
	red: [0xff, 0x55, 0x55],
	orange: [0xff, 0x55, 0x00],
	yellow: [0xff, 0xff, 0x55],
	green: [0x55, 0xff, 0x55],
	teal: [0x00, 0xaa, 0xaa],
	blue: [0x55, 0xaa, 0xff],
	purple: [0xaa, 0x55, 0xff],
	pink: [0xff, 0x55, 0xaa],
	unknown: [0xaa, 0xaa, 0xaa]
};

const EMPTY_TEXT = "Add habits in Settings";

export default class Screen {
	#render;
	#fonts = new Map(); // by resource id, loaded on first use
	#black;
	#white;
	#grey;
	#names; // the current name fonts
	#rows = [];
	#date;
	#letters;

	constructor(render) {
		this.#render = render;
		this.#black = render.makeColor(0, 0, 0);
		this.#white = render.makeColor(255, 255, 255);
		this.#grey = render.makeColor(0xaa, 0xaa, 0xaa);
	}

	// Prepares texts and colours for an overview; `today` is its day number.
	setOverview(overview, today, font) {
		this.#names = NAME_FONTS[font];
		this.#date = this.#label(dateLabel(today), PIXEL_12);
		this.#date.small = this.#label(this.#date.text, PIXEL_10);
		this.#letters = [];
		for (let i = 0; i < DAYS; i++) this.#letters.push(this.#label(dayLetter(today - DAYS + 1 + i), PIXEL_10));
		this.#rows = overview.habits.map((habit) => this.#rowView(habit));
	}

	// Draws one frame; `notice` is a short text over the list's bottom, or undefined.
	draw(frame, notice) {
		const render = this.#render;
		render.begin();
		render.fillRectangle(this.#black, 0, 0, render.width, render.height);
		this.#header(frame);
		for (let i = 0; i < frame.count; i++) {
			const row = frame.rows[i];
			if (row.visible) this.#row(row, this.#rows[i]);
		}
		if (frame.up >= 0) this.#triangle(this.#rows[frame.up].color, 3, 1);
		if (frame.down >= 0) this.#triangle(this.#rows[frame.down].color, 251, -1);
		if (!frame.count) this.#centred(this.#label(EMPTY_TEXT, PIXEL_12), this.#grey, C, frame.headerBottom + 14);
		if (notice) this.#notice(notice);
		render.end();
	}

	#rowView(habit) {
		const shade = SHADES[habit.color];
		const render = this.#render;
		return {
			name: habit.name,
			color: render.makeColor(...shade),
			// 60 % black over the shade, in the 64-colour palette.
			dim: render.makeColor(...shade.map((v) => Math.round((v * 0.4) / 85) * 85)),
			streak: this.#label(streakText(habit.streak), PIXEL_10),
			// 0 empty, 1 half, 2 full
			marks: habit.levels.map((level) => (level >= habit.maxLevel ? 2 : level > 0 ? 1 : 0)),
			cut: new Map() // name texts by font and width
		};
	}

	#header(frame) {
		const title = frame.large ? PIXEL_26 : PIXEL_16;
		if (frame.titleVisible) this.#centred(this.#label("Habitz", title), this.#white, C, frame.titleY + (frame.large ? 1 : 0.6));
		if (frame.dateVisible) this.#centred(frame.large ? this.#date : this.#date.small, this.#grey, C, frame.dateY + 0.5);
	}

	#row(row, view) {
		const render = this.#render;
		const { selected, top, bottom } = row;
		drawShape(render, view.color, top, bottom, selected);

		const ink = selected ? this.#black : view.color;
		const paper = selected ? view.color : this.#black;
		const nameFont = selected ? this.#names.bold : this.#names.regular;
		const width = selected ? nameWidthBeside(row.nameWidth, view.streak.width) : row.nameWidth;
		this.#text(this.#fit(view, nameFont, width), nameFont, selected ? this.#black : this.#white, row.left, row.nameY + 1);
		if (selected && view.streak.width) this.#text(view.streak.text, PIXEL_10, this.#black, row.right - view.streak.width, row.nameY + 0.5);

		// Dots of 8 px (today 12), markers of 10 px (today 14).
		const y = row.markY;
		for (let i = selected ? 0 : DOTS_FROM; i < DAYS; i++) {
			this.#marker(row.markX[i], y, (i === DAYS - 1 ? 6 : 4) + (selected ? 1 : 0), view.marks[i], ink, paper);
		}
		if (!selected) return;
		// While the row grows, its lower lines wait until they fit.
		if (y + 19 < bottom) {
			for (let i = 0; i < DAYS; i++) this.#centred(this.#letters[i], i === DAYS - 1 ? this.#black : view.dim, row.markX[i], y + 14.5);
		}
		if (y + 24 < bottom) render.fillRectangle(this.#black, row.markX[DAYS - 1] - 9, y + 21, 18, 3);
	}

	// A 2 px ring, with its left half or all of it filled.
	#marker(x, y, radius, mark, ink, paper) {
		const render = this.#render;
		render.drawCircle(ink, x, y, radius);
		if (mark === 0) render.drawCircle(paper, x, y, radius - 2);
		else if (mark === 1) render.drawCircle(paper, x, y, radius - 2, 0, 180);
	}

	// 12 px wide and 7 high; its tip is at the screen's edge (dir 1: tip at the top).
	#triangle(color, tip, dir) {
		for (let i = 0; i < 7; i++) {
			const half = Math.round(((i + 0.5) * 6) / 7);
			if (half) this.#render.fillRectangle(color, C - half, tip + dir * i, 2 * half, 1);
		}
	}

	#notice(text) {
		const label = this.#label(text, PIXEL_12);
		this.#render.fillRectangle(this.#black, C - (label.width >> 1) - 8, 216, label.width + 16, 20);
		this.#centred(label, this.#white, C, 226);
	}

	#label(text, font) {
		return { text, font, width: text ? this.#render.getTextWidth(text, this.#font(font)) : 0 };
	}

	#centred(label, color, x, y) {
		this.#text(label.text, label.font, color, Math.round(x - label.width / 2), y);
	}

	// y is the middle of the capitals.
	#text(text, font, color, x, y) {
		this.#render.drawText(text, this.#font(font), color, x, Math.round(y - font.cap / 2) - font.drop);
	}

	// The name, cut to end in "…" where it doesn't fit. Poco can't: its text box is 10,000 px wide.
	#fit(view, font, width) {
		const key = font.id * 1000 + Math.floor(width);
		let text = view.cut.get(key);
		if (text === undefined) {
			text = this.#cutName(view.name, this.#font(font), width);
			view.cut.set(key, text);
		}
		return text;
	}

	#cutName(name, font, width) {
		if (this.#render.getTextWidth(name, font) <= width) return name;
		const chars = Array.from(name);
		while (chars.length) {
			chars.pop();
			const text = `${chars.join("").trimEnd()}…`;
			if (this.#render.getTextWidth(text, font) <= width) return text;
		}
		return "";
	}

	#font({ id }) {
		let font = this.#fonts.get(id);
		if (!font) this.#fonts.set(id, (font = new this.#render.Font(id)));
		return font;
	}
}
