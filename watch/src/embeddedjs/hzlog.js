// The HZ1 log: buffers each tween's frames and prints them once no tween has run for 300 ms,
// so logging never falls inside a measured frame. tools/hz-summary.mjs reads the lines.
// Pure: no SDK imports.

import { msBetween } from "./clock.js";

const FRAMES = 256;
const TWEENS = 32;
const IDLE_MS = 300;
const LINES_PER_TURN = 4; // printed a few at a time, so a press never waits for the log
const TURN_MS = 10;
const FRAME_MS = 33;

export default class HzLog {
	#print;
	#schedule; // (callback, ms) → cancel()
	#heapFree;
	#cancel;

	#t = new Int16Array(FRAMES);
	#gap = new Int16Array(FRAMES);
	#draw = new Int16Array(FRAMES);
	#frames = 0; // in the buffers
	#lost = 0;
	#tweens = []; // {n, kind, src, first (frame), frames, cut, t (last frame's start since the press), dur}
	#running; // the current tween
	#n = 0;
	#last = 0; // the previous frame's start
	#low = Infinity;
	#lowTween = 0;
	#lowPrinted = Infinity;
	#notes = []; // other lines, waiting for their turn
	#printedTweens = 0;
	#printedFrames = 0; // of the tween being printed

	constructor({ print, schedule, heapFree }) {
		this.#print = print;
		this.#schedule = schedule;
		this.#heapFree = heapFree;
	}

	get tweens() {
		return this.#n;
	}

	// Prints a line as soon as the log is idle.
	note(line) {
		this.#notes.push(line);
		if (!this.#running && !this.#cancel) this.#flush();
	}

	tweenStart(kind, src, press) {
		this.#cancel?.();
		this.#cancel = undefined;
		this.#n++;
		this.#running = { n: this.#n, kind, src, first: this.#frames, frames: 0, cut: 0, t: 0, dur: 0 };
		this.#last = press;
	}

	frame(start, end) {
		const tween = this.#running;
		const gap = msBetween(this.#last, start);
		const draw = msBetween(start, end);
		const i = this.#frames;
		this.#last = start;
		tween.t += gap;
		tween.dur = tween.t + draw;
		if (i < FRAMES) {
			this.#t[i] = tween.t;
			this.#gap[i] = gap;
			this.#draw[i] = draw;
			this.#frames++;
			tween.frames++;
		} else {
			this.#lost++;
		}
		const free = this.#heapFree();
		if (free < this.#low) {
			this.#low = free;
			this.#lowTween = tween.n;
		}
	}

	tweenEnd(cut) {
		const tween = this.#running;
		this.#running = undefined;
		tween.cut = cut ? 1 : 0;
		// A tween none of whose frames fitted has no figures to print.
		if (!tween.frames) return this.#idle();
		if (this.#tweens.length < TWEENS) this.#tweens.push(tween);
		else this.#lost += tween.frames;
		this.#idle();
	}

	#idle() {
		this.#cancel = this.#schedule(() => this.#flush(), IDLE_MS);
	}

	#flush() {
		this.#cancel = undefined;
		for (let i = 0; i < LINES_PER_TURN; i++) {
			const line = this.#nextLine();
			if (line === undefined) return;
			this.#print(line);
		}
		this.#cancel = this.#schedule(() => this.#flush(), TURN_MS);
	}

	#nextLine() {
		const tween = this.#tweens[this.#printedTweens];
		if (tween) {
			const i = this.#printedFrames++;
			if (i < tween.frames) {
				const at = tween.first + i;
				return `HZ1 f n=${tween.n} i=${i} t=${this.#t[at]} gap=${this.#gap[at]} draw=${this.#draw[at]}`;
			}
			this.#printedTweens++;
			this.#printedFrames = 0;
			return this.#tweenLine(tween);
		}
		// All printed: the buffers start again.
		this.#tweens.length = this.#printedTweens = this.#frames = 0;
		if (this.#low < this.#lowPrinted) {
			this.#lowPrinted = this.#low;
			return `HZ1 heap low=${this.#low} n=${this.#lowTween}`;
		}
		if (this.#lost) {
			const line = `HZ1 lost frames=${this.#lost}`;
			this.#lost = 0;
			return line;
		}
		return this.#notes.shift();
	}

	#tweenLine({ n, kind, src, first, frames, cut, dur }) {
		const gaps = this.#gap.slice(first + 1, first + frames).sort();
		const draws = this.#draw.slice(first, first + frames).sort();
		let drop = 0;
		for (const gap of gaps) drop += Math.max(0, Math.floor((gap + 16) / FRAME_MS) - 1);
		return `HZ1 tw n=${n} kind=${kind} src=${src} cut=${cut} frames=${frames} dur=${dur} gap=${medMax(gaps)} draw=${medMax(draws)} drop=${drop} lat=${this.#gap[first]}`;
	}
}

// "median/max" of sorted values; 0/0 without any.
const medMax = (sorted) => {
	const k = sorted.length;
	return k ? `${sorted[(k - 1) >> 1]}/${sorted[k - 1]}` : "0/0";
};
