// Short spans of time. The gabbro emulator's clock can step its seconds and milliseconds at
// different moments, so two readings may be a second off; modulo 1000 the difference is right
// for anything under a second. Both spike arms measure this way. Pure: no SDK imports.

// Milliseconds from one Date.now() to a later one less than a second after it.
export const msBetween = (from, to) => {
	return (((to - from) % 1000) + 1000) % 1000;
};
