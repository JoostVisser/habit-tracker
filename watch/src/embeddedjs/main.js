import Poco from "commodetto/Poco";
import Timer from "timer";
import Button from "pebble/button";
import Screen from "./draw.js";
import HzLog from "./hzlog.js";
import { msBetween } from "./clock.js";
import { restLayout, newFrame, blend, easeInOut, TWEEN_MS, FRAME_MS } from "./layout.js";
import { buildOverview, nextLevel } from "./overview.js";
import { seedModel } from "./settings.js";
import { setLevel } from "./store.js";
import { habitDay, isoDate, pad2 } from "./days.js";

const screenView = new Screen(new Poco(screen));
const frame = newFrame();
const log = new HzLog({
	print: (line) => console.log(line),
	schedule(callback, ms) {
		const timer = Timer.set(callback, ms);
		return () => Timer.clear(timer);
	},
	heapFree: Natives.heap_free
});

let today = habitDayNow();
let model = seedModel(today);
let overview;
let layout; // the layout at rest, or the running tween's end
let tween; // {from, last (the previous frame's start), elapsed (ms since the press), timer}
let notice;

start();

function start() {
	log.note(`HZ1 start arm=alloy heap=${Natives.heap_free()} total=${Natives.heap_free() + Natives.heap_used()} xs=na`);
	logDay();
	refresh();
	layout = restLayout(overview.habits.length, 0);
	drawRest();

	new Button({ types: ["up", "down"], single: true, onPush: (down, button) => press(button, "btn") });
	new Button({ type: "select", single: true, onPush: () => press("select", "btn") });
}

function press(button, src) {
	const now = Date.now();
	if (button === "select") select(src, now);
	else move(button, src, now);
}

// Up and Down: one tween to the layout with the next row selected. No wrap at the ends.
function move(button, src, now) {
	const sel = layout.sel + (button === "down" ? 1 : -1);
	if (sel < 0 || sel >= layout.count) return;
	cutTween();
	log.tweenStart(button, src, now);
	tween = { from: layout, last: now, elapsed: 0 };
	layout = restLayout(layout.count, sel);
	drawTweenFrame();
}

// Select steps today's level: a "tween" of one frame.
function select(src, now) {
	if (!layout.count) return;
	cutTween();
	const { id, level, maxLevel } = overview.habits[layout.sel];
	log.tweenStart("select", src, now);
	setLevel(model, model.habits[id], today, nextLevel(level, maxLevel));
	refresh();
	const start = Date.now();
	drawRest();
	log.frame(start, Date.now());
	log.tweenEnd(false);
}

// Progress follows the clock, so a slow frame skips ahead; the last frame is the exact end.
function drawTweenFrame() {
	const start = Date.now();
	tween.elapsed += msBetween(tween.last, start);
	tween.last = start;
	const t = Math.min(1, tween.elapsed / TWEEN_MS);
	blend(frame, tween.from, layout, t < 1 ? easeInOut(t) : 1);
	screenView.draw(frame, notice);
	const end = Date.now();
	log.frame(start, end);
	if (t < 1) {
		tween.timer = Timer.set(drawTweenFrame, Math.max(0, FRAME_MS - msBetween(start, end)));
	} else {
		tween = undefined;
		log.tweenEnd(false);
	}
}

// Ends a running tween where it stands; what follows starts from its end layout.
function cutTween() {
	if (!tween) return;
	Timer.clear(tween.timer);
	tween = undefined;
	log.tweenEnd(true);
}

function drawRest() {
	screenView.draw(blend(frame, layout, layout, 1), notice);
}

function refresh() {
	overview = buildOverview(model, today);
	screenView.setOverview(overview, today, model.font);
}

function habitDayNow() {
	const now = new Date();
	return habitDay(now.getFullYear(), now.getMonth() + 1, now.getDate(), now.getHours());
}

function logDay() {
	const now = new Date();
	const local = `${now.getFullYear()}-${pad2(now.getMonth() + 1)}-${pad2(now.getDate())}T${pad2(now.getHours())}:${pad2(now.getMinutes())}`;
	log.note(`HZ1 day today=${isoDate(today)} local=${local}`);
}
