// The overview the screen reads, shaped like the API's GET /overview, so an API version can
// feed the same screen. Built from storage. Pure: no SDK imports.

import { SLOTS, cappedLevel, currentStreakOf } from "./store.js";
import { PALETTE } from "./settings.js";
import { isoDate } from "./days.js";

export const DAYS = 7;

// {today, days, habits: [{id (slot), name, maxLevel, color, level, levels (oldest → today), streak}]}
export const buildOverview = (model, today) => {
	const habits = [];
	for (let slot = 0; slot < SLOTS; slot++) {
		const habit = model.habits[slot];
		if (habit) habits.push(habitView(model, habit, slot, today));
	}
	return { today: isoDate(today), days: DAYS, habits };
};

// "" without a streak: the design shows nothing rather than "0 days".
export const streakText = (streak) => {
	return streak === 0 ? "" : streak === 1 ? "1 day" : `${streak} days`;
};

export const nextLevel = (level, maxLevel) => {
	return (level + 1) % (maxLevel + 1);
};

const habitView = (model, habit, slot, today) => {
	const levels = [];
	for (let day = today - DAYS + 1; day <= today; day++) levels.push(cappedLevel(model, habit, day));
	return {
		id: slot,
		name: habit.name,
		maxLevel: habit.maxLevel,
		color: PALETTE[habit.color] ?? "unknown",
		level: levels[DAYS - 1],
		levels,
		streak: currentStreakOf(model, habit, today)
	};
};
