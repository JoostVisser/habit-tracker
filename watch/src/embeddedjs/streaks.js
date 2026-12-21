// The streak rule of backend/src/habit_tracker_api/streaks.py over a window of days.
// Pure: no SDK imports. backend/tests/streak_cases.json pins it down.
//
// levelAt(day) is a stored level; a done day has a level of 1 or more (capping at maxLevel,
// which is at least 1, never changes that). `first` is the window's oldest day, and `carry` the
// length of the run of done days that ends the day before it.

// Consecutive done days ending today, or yesterday while today is still open.
export const currentStreak = (levelAt, first, today, carry) => {
	let day = levelAt(today) >= 1 ? today : today - 1;
	let streak = 0;
	while (day >= first && levelAt(day) >= 1) {
		streak++;
		day--;
	}
	return day < first ? streak + carry : streak;
};

// The longest run up to today, over all history: longestBefore covers the days before the window.
export const longestStreak = (levelAt, first, today, carry, longestBefore) => {
	let longest = Math.max(longestBefore, carry);
	let run = carry;
	for (let day = first; day <= today; day++) {
		run = levelAt(day) >= 1 ? run + 1 : 0;
		if (run > longest) longest = run;
	}
	return longest;
};
