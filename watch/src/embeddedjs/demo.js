// The demo: press sequence S1 (docs/architecture.md, Spike measurement) played by timers
// through the same handlers as real presses, for the real watch. Pure: no SDK imports.

const GROUP_GAP_MS = 1500;
const END_MS = 1000; // after the last press: its tween is over
const GROUPS = [
	["down", 5, 600],
	["select", 6, 600],
	["up", 5, 600],
	["down", 5, 150],
	["up", 5, 150]
];

// [wait before it (ms), button] for every press.
export const sequence = () => {
	const steps = [];
	let wait = GROUP_GAP_MS;
	for (const [button, count, period] of GROUPS) {
		for (let i = 0; i < count; i++) {
			steps.push([wait, button]);
			wait = period;
		}
		wait = GROUP_GAP_MS;
	}
	return steps;
};

// Plays the sequence: press(button) per step, then done(). schedule(callback, ms) returns a
// cancel function. Returns a function that stops the demo.
export const play = ({ schedule, press, done }) => {
	const steps = sequence();
	let i = 0;
	let cancel;
	next();
	return () => cancel();

	function next() {
		if (i === steps.length) {
			cancel = schedule(done, END_MS);
			return;
		}
		const [wait, button] = steps[i++];
		cancel = schedule(() => {
			next(); // first, so a slow press doesn't delay the ones after it
			press(button);
		}, wait);
	}
};
