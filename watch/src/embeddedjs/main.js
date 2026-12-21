// Habitz on the watch: wires the buttons, the clock, the settings message and the storage to
// the pure modules (days, streaks, store, settings, overview, layout) and the screen.
//
// Functions here and in the other modules are arrow constants: memory is tight (see
// spike/alloy/REPORT.md), and in XS a function declaration takes three more slots.

import Poco from "commodetto/Poco";
import Timer from "timer";
import Button from "pebble/button";
import Message from "pebble/message";
import Screen from "./draw.js";
import Persist, { DAMAGED } from "./persist.js";
import HzLog from "./hzlog.js";
import { play } from "./demo.js";
import { msBetween } from "./clock.js";
import { restLayout, newFrame, blend, easeInOut, TWEEN_MS, FRAME_MS } from "./layout.js";
import { buildOverview, nextLevel } from "./overview.js";
import { applySettings, seedModel } from "./settings.js";
import { advance, setLevel } from "./store.js";
import { habitDay, isoDate, pad2 } from "./days.js";

const FONTS = 3; // name fonts: Barlow, Roboto Condensed, Atkinson Hyperlegible
const HOLD_MS = 500; // a held Select: the next font …
const DEMO_HOLD_MS = 2000; // … or, held this long, the demo
const NOTICE_MS = 3000;
const INBOX_BYTES = 1024; // the largest settings message is 660 B
const FIRST_KEY = 10000; // the build numbers the message keys from here
const LAST_KEY = 10026;

let view;
let frame;
let log;
let persist;
let today; // the habit day, as a day number
let model;
let overview;
let layout; // at rest, or the end of the running tween
let tween; // {from, last (the previous frame's start), elapsed (ms since the press), cancel}
let notice; // a short text over the list
let cancelNotice;
let stopPlaying; // stops the demo while it plays
let hold; // {long, cancel} while Select is held

const start = () => {
	log = new HzLog({ print: (line) => console.log(line), schedule, heapFree: Natives.heap_free });
	log.note(`HZ1 start arm=alloy heap=${Natives.heap_free()} total=${Natives.heap_free() + Natives.heap_used()} xs=na`);
	view = new Screen(new Poco(screen));
	frame = newFrame();
	persist = new Persist(onStoreError);
	today = habitDayNow();
	logDay();
	model = persist.load(today);
	if (!model) {
		model = seedModel(today);
		persist.saveAll(model);
	} else if (advance(model, today) || persist.behind) {
		persist.saveAll(model);
	}
	log.note(`HZ1 store bytes=${persist.usedBytes()}`);
	refresh();
	showRow(0);

	new Button({ types: ["up", "down"], single: true, onPush: (down, button) => onPress(button) });
	new Button({
		type: "select",
		single: true,
		long: { delay: HOLD_MS },
		onPush: (down, button, kind) => (kind === "long" ? onHold(down) : onPress("select"))
	});
	new SettingsMessage({ keys: new Map(), input: INBOX_BYTES, output: 64, onReadable() { onSettings(this.read()); } });
	watch.addEventListener("minutechange", onMinute);
};

const onPress = (button) => {
	const now = Date.now();
	if (stopDemo()) return;
	press(button, "btn", now);
};

const press = (button, src, now) => {
	if (button === "select") select(src, now);
	else move(button, src, now);
};

// Up and Down: one tween to the layout with the next row selected. No wrap at the ends.
const move = (button, src, now) => {
	const sel = layout.sel + (button === "down" ? 1 : -1);
	if (sel < 0 || sel >= layout.count) return;
	cutTween();
	log.tweenStart(button, src, now);
	tween = { from: layout, last: now, elapsed: 0 };
	layout = restLayout(layout.count, sel);
	drawTweenFrame();
};

// Select steps today's level: a "tween" of one frame, then the write.
const select = (src, now) => {
	if (!layout.count) return;
	cutTween();
	const { id, level, maxLevel } = overview.habits[layout.sel];
	if (!setLevel(model, model.habits[id], today, nextLevel(level, maxLevel))) {
		drawRest(); // the clock is a year behind the stored days
		return;
	}
	log.tweenStart("select", src, now);
	refresh();
	const start = Date.now();
	drawRest();
	log.frame(start, Date.now());
	log.tweenEnd(false);
	persist.saveDays(model, id);
};

// Progress follows the clock, so a slow frame skips ahead; the last frame is the exact end.
const drawTweenFrame = () => {
	const start = Date.now();
	tween.elapsed += msBetween(tween.last, start);
	tween.last = start;
	const t = Math.min(1, tween.elapsed / TWEEN_MS);
	view.draw(blend(frame, tween.from, layout, easeInOut(t)), notice);
	const end = Date.now();
	log.frame(start, end);
	if (t < 1) {
		tween.cancel = schedule(drawTweenFrame, Math.max(0, FRAME_MS - msBetween(start, end)));
	} else {
		tween = undefined;
		log.tweenEnd(false);
	}
};

// Ends a running tween at once; what follows starts from its end layout.
const cutTween = () => {
	if (!tween) return;
	tween.cancel();
	tween = undefined;
	log.tweenEnd(true);
};

// Select held: the next name font on release, or the demo when held long enough.
const onHold = (down) => {
	if (down) {
		if (stopDemo()) return;
		hold = { long: false };
		hold.cancel = schedule(() => (hold.long = true), DEMO_HOLD_MS - HOLD_MS);
	} else if (hold) {
		const { long, cancel } = hold;
		hold = undefined;
		cancel();
		if (long) startDemo();
		else nextFont();
	}
};

const nextFont = () => {
	model.font = (model.font + 1) % FONTS;
	persist.saveFont(model);
	update();
};

const startDemo = () => {
	cutTween();
	log.note("HZ1 demo start");
	showRow(0);
	const before = log.tweens;
	stopPlaying = play({
		schedule,
		press: (button) => press(button, "demo", Date.now()),
		done() {
			stopPlaying = undefined;
			log.note(`HZ1 demo end tweens=${log.tweens - before}`);
		}
	});
};

const stopDemo = () => {
	if (!stopPlaying) return false;
	stopPlaying();
	stopPlaying = undefined;
	log.note("HZ1 demo cancel");
	return true;
};

const onSettings = (message) => {
	const result = applySettings(model, message, today);
	if (result.format !== undefined) {
		log.note(`HZ1 settings ignored format=${result.format}`);
		return;
	}
	model = result.model;
	if (result.reset) {
		persist.wipe();
		persist.saveAll(model);
	} else if (result.touched.length) {
		persist.saveSlots(model, result.touched);
	}
	log.note(`HZ1 settings applied added=${result.added} removed=${result.removed} changed=${result.changed}`);
	if (result.probe) {
		const { bytes, keys, err } = persist.probe(result.probe === 2);
		log.note(`HZ1 store probe bytes=${bytes} keys=${keys} max=na err=${err}`);
	}
	update(result.reset);
};

const onMinute = () => {
	const day = habitDayNow();
	if (day === today) return;
	today = day;
	logDay();
	if (advance(model, today)) persist.saveAll(model);
	update();
};

const onStoreError = (key, code) => {
	log.note(`HZ1 error store key=${key} code=${code}`);
	if (code === DAMAGED) return; // found while loading: nothing failed to save
	const shown = notice; // a save of every record can fail many times
	notice = "Not saved";
	cancelNotice?.();
	cancelNotice = schedule(() => {
		cancelNotice = notice = undefined;
		if (!tween) drawRest();
	}, NOTICE_MS);
	if (!shown && layout && !tween) drawRest();
};

// After a change to the model: the same habit stays selected, or the first with `fromTop`.
const update = (fromTop) => {
	const id = overview.habits[layout.sel]?.id;
	refresh();
	const { habits } = overview;
	const same = fromTop ? 0 : habits.findIndex((habit) => habit.id === id);
	showRow(same >= 0 ? same : Math.max(0, Math.min(layout.sel, habits.length - 1)));
};

const refresh = () => {
	overview = buildOverview(model, today);
	view.setOverview(overview, today, model.font);
};

const showRow = (sel) => {
	cutTween();
	layout = restLayout(overview.habits.length, sel);
	drawRest();
};

const drawRest = () => {
	view.draw(blend(frame, layout, layout, 1), notice);
};

const schedule = (callback, ms) => {
	const timer = Timer.set(callback, ms);
	return () => Timer.clear(timer);
};

const habitDayNow = () => {
	const now = new Date();
	return habitDay(now.getFullYear(), now.getMonth() + 1, now.getDate(), now.getHours());
};

const logDay = () => {
	const now = new Date();
	const local = `${now.getFullYear()}-${pad2(now.getMonth() + 1)}-${pad2(now.getDate())}T${pad2(now.getHours())}:${pad2(now.getMinutes())}`;
	log.note(`HZ1 day today=${isoDate(today)} local=${local}`);
};

// A Message only becomes readable for keys it knows. Naming all 27 costs 2 KB of heap, so this
// one says which numbers it takes, and read() keeps the numbers.
class SettingsMessage extends Message {
	match(code) {
		return code >= FIRST_KEY && code <= LAST_KEY;
	}
}

start();
