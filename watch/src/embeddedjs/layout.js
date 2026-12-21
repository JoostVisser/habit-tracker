// The screen's geometry: where everything sits for a selected row (restLayout), and in between
// two such layouts (blend). Pure: no SDK imports; draw.js does the drawing. Numbers come from
// the design canvas and docs/architecture.md, Screen design. Pixels on the 260×260 screen.

const C = 130; // the screen's centre
const R = 124; // rows follow this circle
const OUTLINE = 2;

const TOP = 10; // the list's area, between the two triangles
const BOTTOM = 240;
const GAP = 4;
const COLLAPSED_H = 28;
const SELECTED_H = 66;
const NEXT_H = GAP + COLLAPSED_H; // a row under the selected one
const NAME_Y = 14; // from a row's top to the middle of its name, and of a collapsed row's dots
const STRIP_Y = 38; // … and of the week strip's markers

const HEADER_H = 32; // small header
const LARGE_HEADER_H = 64; // opening header of a long list
const HEADER_GROW = 48; // most spare height a short list gives to the header
const LARGE_FROM = HEADER_H + 16;

// The selected row stays in this band, where the screen is wide enough for the week strip.
export const SAFE_TOP = 46;
export const SAFE_BOTTOM = 214;

export const STRIP_W = 176;
export const STRIP_LEFT = C - STRIP_W / 2;
export const DAYS = 7;
const DAY_W = STRIP_W / DAYS;
const DOTS = 3; // days a collapsed row shows
const DOTS_W = 36; // 8 + 4 + 8 + 4 + 12
const DOT_STEP = 12;
const DOTS_GAP = 8; // between the name and the dots
const STREAK_GAP = 6; // between the name and the streak

export const TWEEN_MS = 250;
export const FRAME_MS = 33;

export const easeInOut = (t) => {
	return t < 0.5 ? 4 * t * t * t : 1 - (2 - 2 * t) ** 3 / 2;
};

// The layout at rest with row `sel` of `count` selected. Every row is there, on screen or not,
// so blend can move them. A row is only its top and its text's edges, as memory is tight; the
// rest follows from those (blendRow).
export const restLayout = (count, sel) => {
	const tops = [];
	let y = HEADER_H + GAP;
	for (let i = 0; i < count; i++) {
		tops.push(y);
		y += (i === sel ? SELECTED_H : COLLAPSED_H) + GAP;
	}
	const spare = BOTTOM - TOP - (y - GAP);

	// First the roomy layout: a short list gives its spare height to the header, a longer one
	// opens on a large header. It holds while the selected row is in the safe band.
	const grow = spare > 0 ? Math.min(spare, HEADER_GROW) : LARGE_HEADER_H - HEADER_H;
	const roomyOffset = spare > 0 ? TOP + Math.round((spare - grow) / 2) : TOP;
	const roomyTop = count ? tops[sel] + grow + roomyOffset : SAFE_TOP;
	const roomy = roomyTop >= SAFE_TOP && roomyTop + SELECTED_H <= SAFE_BOTTOM;

	const offset = roomy ? roomyOffset : scrollOffset(tops[sel], sel < count - 1);
	const headerH = roomy ? HEADER_H + grow : HEADER_H;
	const shift = offset + headerH - HEADER_H;
	const large = headerH >= LARGE_FROM;
	return {
		count,
		sel,
		large,
		// Middles of the title's and the date's line boxes. The large pair rests on the list.
		titleY: large ? offset + headerH - 37 : offset + 9.5,
		dateY: large ? offset + headerH - 12.5 : offset + 26,
		headerBottom: offset + headerH,
		rows: tops.map((top, i) => restRow(top + shift, i === sel))
	};
};

export const newFrame = () => {
	return { count: 0, large: false, titleY: 0, dateY: 0, headerBottom: 0, titleVisible: false, dateVisible: false, up: -1, down: -1, rows: [] };
};

// Fills `frame` with the picture at eased progress p from layout a to b. Rows are matched by
// habit and markers by date. Positions move; what can't (fonts, fill, letters) switches halfway.
export const blend = (frame, a, b, p) => {
	const shown = p < 0.5 ? a : b;
	frame.count = b.count;
	frame.large = shown.large;
	frame.titleY = mix(a.titleY, b.titleY, p);
	frame.dateY = mix(a.dateY, b.dateY, p);
	frame.headerBottom = shown.headerBottom;
	// The header's lines go once the circle is too narrow for them.
	frame.titleVisible = frame.titleY >= 15;
	frame.dateVisible = frame.dateY >= 16;
	frame.up = frame.down = -1;
	for (let i = 0; i < b.count; i++) {
		const row = (frame.rows[i] ??= { markX: new Int16Array(DAYS) });
		blendRow(row, a.rows[i], a.sel === i, b.rows[i], b.sel === i, p);
		row.selected = shown.sel === i;
		row.nameWidth = nameWidth(shown.rows[i], row.selected);
		// A triangle points to the nearest hidden row.
		if (!row.visible) {
			if (row.top < C) frame.up = i;
			else if (frame.down < 0) frame.down = i;
		}
	}
	return frame;
};

// Draws a row's shape as scanlines through render.fillRectangle(color, x, y, w, h), with equal
// lines joined. It never leaves the circle.
export const drawShape = (render, color, top, bottom, filled) => {
	const end = Math.min(bottom, C + R);
	let y = Math.max(top, C - R);
	while (y < end) {
		const half = HALF[y];
		const hole = filled || y < top + OUTLINE || y >= bottom - OUTLINE ? -1 : HOLE[y];
		const from = y;
		do y++;
		while (y < end && HALF[y] === half && (filled || y < top + OUTLINE || y >= bottom - OUTLINE ? -1 : HOLE[y]) === hole);
		if (half <= 0) continue;
		if (hole < 0) {
			render.fillRectangle(color, C - half, from, 2 * half, y - from);
		} else {
			render.fillRectangle(color, C - half, from, half - hole, y - from);
			render.fillRectangle(color, C + hole, from, half - hole, y - from);
		}
	}
};

// Width left for the selected row's name beside its streak text (0 wide without one).
export const nameWidthBeside = (nameWidth, streakWidth) => {
	return streakWidth ? nameWidth - streakWidth - STREAK_GAP : nameWidth;
};

// With the small header: scroll just far enough that the selected row ends inside the safe
// band and the row after it is whole; never down past the top.
const scrollOffset = (selTop, hasNext) => {
	const selBottom = selTop + SELECTED_H;
	return Math.min(TOP, SAFE_BOTTOM - selBottom, hasNext ? BOTTOM - selBottom - NEXT_H : TOP);
};

// A collapsed row insets its name and dots from the curve at their own height; the selected
// row's name and streak use the full width at theirs.
const restRow = (top, selected) => {
	const y = top + NAME_Y;
	return selected
		? { top, left: C - halfAt(y, 9) + 11, right: C + halfAt(y, 9) - 11 }
		: { top, left: C - halfAt(y, 10) + 11, right: C + halfAt(y, 6) - 7 };
};

const nameWidth = ({ left, right }, selected) => (selected ? right - left : right - left - DOTS_W - DOTS_GAP);

const blendRow = (row, a, aSelected, b, bSelected, p) => {
	const top = mix(a.top, b.top, p);
	const bottom = top + mix(aSelected ? SELECTED_H : COLLAPSED_H, bSelected ? SELECTED_H : COLLAPSED_H, p);
	row.top = Math.round(top);
	row.bottom = Math.round(bottom);
	row.visible = top >= TOP - 2 && bottom <= BOTTOM + 2;
	if (!row.visible) return;
	row.left = Math.round(mix(a.left, b.left, p));
	row.right = Math.round(mix(a.right, b.right, p));
	row.nameY = top + NAME_Y;
	row.markY = Math.round(top + mix(aSelected ? STRIP_Y : NAME_Y, bSelected ? STRIP_Y : NAME_Y, p));
	for (let i = 0; i < DAYS; i++) row.markX[i] = Math.round(mix(dayX(i, a.right, aSelected), dayX(i, b.right, bSelected), p));
};

// The middle of a day's marker: in the week strip, which has one place everywhere, or among
// the dots at the row's right end. There the older days line up to the left, unseen, so the
// week unfolds from the dots.
const dayX = (i, right, selected) => {
	if (selected) return STRIP_LEFT + DAY_W * (i + 0.5);
	return i === DAYS - 1 ? right - 6 : right - DOTS_W + 4 + DOT_STEP * (i - (DAYS - DOTS));
};

const mix = (a, b, p) => {
	return a + (b - a) * p;
};

// Half the chord across a band of ±k px around y.
const halfAt = (y, k) => {
	const far = Math.max(Math.abs(y - k - C), Math.abs(y + k - C));
	return Math.sqrt(Math.max(0, R * R - far * far));
};

// Per scanline y (the pixels between y and y + 1): half the chord, rounded in; −1 outside.
const chords = (radius) => {
	const out = new Int16Array(2 * C);
	for (let y = 0; y < 2 * C; y++) {
		const far = Math.max(C - y, y + 1 - C);
		out[y] = far > radius ? -1 : Math.floor(Math.sqrt(radius * radius - far * far));
	}
	return out;
};

// Row half-widths per scanline: the widest line that stays inside the circle, and the hole of
// an outline (−1: no hole). Last, as they need chords.
const HALF = chords(R);
const HOLE = chords(R - OUTLINE);
