// Day numbers (days since 1970-01-01) and the habit day. Pure: no SDK imports.

const ROLLOVER_HOUR = 4; // the habit day starts at 04:00 (ADR 0005)
const LETTERS = "MTWTFSS";
const DAYS = ["MON", "TUE", "WED", "THU", "FRI", "SAT", "SUN"];
const MONTHS = ["JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"];

// The habit day of a local time. Works on calendar fields only, so DST can't shift it.
export const habitDay = (year, month, day, hour) => {
	return dayNumber(year, month, day) - (hour < ROLLOVER_HOUR ? 1 : 0);
};

// "FRI 18 DEC"
export const dateLabel = (day) => {
	const { month, day: d } = civil(day);
	return `${DAYS[weekday(day)]} ${d} ${MONTHS[month - 1]}`;
};

// "M" … "S"
export const dayLetter = (day) => {
	return LETTERS[weekday(day)];
};

// "2026-12-18"
export const isoDate = (day) => {
	const { year, month, day: d } = civil(day);
	return `${year}-${pad2(month)}-${pad2(d)}`;
};

export const pad2 = (n) => {
	return n < 10 ? `0${n}` : `${n}`;
};

// Hinnant's days_from_civil: month 1–12.
export const dayNumber = (year, month, day) => {
	const y = month <= 2 ? year - 1 : year;
	const era = Math.floor(y / 400);
	const yearOfEra = y - era * 400;
	const dayOfYear = Math.floor((153 * (month + (month > 2 ? -3 : 9)) + 2) / 5) + day - 1;
	const dayOfEra = yearOfEra * 365 + Math.floor(yearOfEra / 4) - Math.floor(yearOfEra / 100) + dayOfYear;
	return era * 146097 + dayOfEra - 719468;
};

// Hinnant's civil_from_days, the inverse.
const civil = (dayNo) => {
	const z = dayNo + 719468;
	const era = Math.floor(z / 146097);
	const doe = z - era * 146097;
	const yoe = Math.floor((doe - Math.floor(doe / 1460) + Math.floor(doe / 36524) - Math.floor(doe / 146096)) / 365);
	const doy = doe - (365 * yoe + Math.floor(yoe / 4) - Math.floor(yoe / 100));
	const mp = Math.floor((5 * doy + 2) / 153);
	const month = mp < 10 ? mp + 3 : mp - 9;
	return {
		year: yoe + era * 400 + (month <= 2 ? 1 : 0),
		month,
		day: doy - Math.floor((153 * mp + 2) / 5) + 1
	};
};

// Monday is 0; 1970-01-01 was a Thursday.
const weekday = (day) => {
	return (((day + 3) % 7) + 7) % 7;
};
