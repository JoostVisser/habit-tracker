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
	red: 0xff5555,
	orange: 0xff5500,
	yellow: 0xffff55,
	green: 0x55ff55,
	teal: 0x00aaaa,
	blue: 0x55aaff,
	purple: 0xaa55ff,
	pink: 0xff55aa,
	unknown: 0xaaaaaa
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
	#title;
	#titleSmall;
	#date;
	#dateSmall;
	#letters;

	constructor(render) {
		this.#render = render;
		this.#black = render.makeColor(0, 0, 0);
		this.#white = render.makeColor(255, 255, 255);
		this.#grey = render.makeColor(0xaa, 0xaa, 0xaa);
		this.#title = this.#label("Habitz", PIXEL_26);
		this.#titleSmall = this.#label("Habitz", PIXEL_16);
	}

	// Prepares texts and colours for an overview; `today` is its day number.
	setOverview(overview, today, font) {
		if (this.#names !== NAME_FONTS[font]) {
			if (this.#names) for (const { id } of [this.#names.regular, this.#names.bold]) this.#fonts.delete(id);
			this.#names = NAME_FONTS[font];
		}
		this.#date = this.#label(dateLabel(today), PIXEL_12);
		this.#dateSmall = this.#label(this.#date.text, PIXEL_10);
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
		return {
			habit,
			regular: this.#label(habit.name, this.#names.regular),
			bold: this.#label(habit.name, this.#names.bold),
			streak: this.#label(streakText(habit.streak), PIXEL_10),
			color: this.#color(shade, 1),
			dim: this.#color(shade, 0.4) // as 60 % black over the shade
		};
	}

	// A shade, or a darker one, in Pebble's 64 colours (steps of 85).
	#color(rgb, light) {
		const [r, g, b] = [rgb >> 16, (rgb >> 8) & 255, rgb & 255].map((v) => Math.round((v * light) / 85) * 85);
		return this.#render.makeColor(r, g, b);
	}

	#header(frame) {
		if (frame.titleVisible) this.#centred(frame.large ? this.#title : this.#titleSmall, this.#white, C, frame.titleY + (frame.large ? 1 : 0.6));
		if (frame.dateVisible) this.#centred(frame.large ? this.#date : this.#dateSmall, this.#grey, C, frame.dateY + 0.5);
	}

	#row(row, view) {
		const render = this.#render;
		const { selected, top, bottom } = row;
		drawShape(render, view.color, top, bottom, selected);

		const ink = selected ? this.#black : view.color;
		const paper = selected ? view.color : this.#black;
		const name = selected ? view.bold : view.regular;
		const width = selected ? nameWidthBeside(row.nameWidth, view.streak.width) : row.nameWidth;
		this.#text(this.#fit(name, width), name.font, selected ? this.#black : this.#white, row.left, row.nameY + 1);
		if (selected && view.streak.width) this.#text(view.streak.text, PIXEL_10, this.#black, row.right - view.streak.width, row.nameY + 0.5);

		// Dots of 8 px (today 12), markers of 10 px (today 14).
		const y = row.markY;
		for (let i = selected ? 0 : DOTS_FROM; i < DAYS; i++) {
			this.#marker(row.markX[i], y, (i === DAYS - 1 ? 6 : 4) + (selected ? 1 : 0), view.habit, i, ink, paper);
		}
		if (!selected) return;
		// While the row grows, its lower lines wait until they fit.
		if (y + 19 < bottom) {
			for (let i = 0; i < DAYS; i++) this.#centred(this.#letters[i], i === DAYS - 1 ? this.#black : view.dim, row.markX[i], y + 14.5);
		}
		if (y + 24 < bottom) render.fillRectangle(this.#black, row.markX[DAYS - 1] - 9, y + 21, 18, 3);
	}

	// A 2 px ring; a level fills its left half, the habit's highest level all of it.
	#marker(x, y, radius, { levels, maxLevel }, day, ink, paper) {
		const render = this.#render;
		render.drawCircle(ink, x, y, radius);
		if (levels[day] === 0) render.drawCircle(paper, x, y, radius - 2);
		else if (levels[day] < maxLevel) render.drawCircle(paper, x, y, radius - 2, 0, 180);
	}

	// 12 px wide and 7 high; its tip is at the screen's edge (dir 1: tip at the top).
	#triangle(color, tip, dir) {
		for (let i = 0; i < 7; i++) {
			const half = Math.round(((i + 0.5) * 6) / 7);
			if (half) this.#render.fillRectangle(color, C - half, tip + dir * i, 2 * half, 1);
		}
	}

	// A white box with a black edge over whatever is there.
	#notice(text) {
		const label = this.#label(text, PIXEL_12);
		const left = C - (label.width >> 1) - 8;
		this.#render.fillRectangle(this.#black, left - 2, 214, label.width + 20, 24);
		this.#render.fillRectangle(this.#white, left, 216, label.width + 16, 20);
		this.#centred(label, this.#black, C, 226);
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
	#fit(label, width) {
		if (label.width <= width) return label.text;
		// Kept for the last width: a tween changes it once, halfway.
		if (label.cutWidth !== width) {
			label.cutWidth = width;
			label.cut = this.#cutName(label.text, this.#font(label.font), width);
		}
		return label.cut;
	}

	#cutName(name, font, width) {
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
