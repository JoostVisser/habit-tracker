// Reads and writes the model in device.keyValue. The records are in store.js.
// A write that fails throws in Pebble's store; here it reports the key and goes on.

import { SLOTS, decodeHabit, decodeMeta, emptyModel, encodeHabit, encodeMeta } from "./store.js";

const PROBE_BYTES = 256;
const PROBE_PREFIX = "p";

export default class Persist {
	#store = device.keyValue.open({ path: "habitz", format: "buffer" });
	#onError;

	constructor(onError) {
		this.#onError = onError; // (key, code)
	}

	// The stored model, or null on the first launch. A damaged slot reads as empty.
	load() {
		const meta = decodeMeta(this.#read("meta"));
		if (!meta) return null;
		const model = emptyModel(meta.anchor);
		model.font = meta.font;
		for (let slot = 0; slot < SLOTS; slot++) {
			if (meta.mask & (1 << slot)) model.habits[slot] = decodeHabit(this.#read(`h${slot}`), this.#read(`d${slot}`));
		}
		return model;
	}

	saveAll(model) {
		let ok = this.saveMeta(model);
		for (let slot = 0; slot < SLOTS; slot++) ok = this.saveSlot(model, slot) && ok;
		return ok;
	}

	saveMeta(model) {
		return this.#write("meta", encodeMeta(model));
	}

	// The habit and its days; an empty slot's records go.
	saveSlot(model, slot) {
		const habit = model.habits[slot];
		if (habit) return this.#write(`h${slot}`, encodeHabit(habit)) && this.saveDays(model, slot);
		this.#store.delete(`h${slot}`);
		this.#store.delete(`d${slot}`);
		return true;
	}

	saveDays(model, slot) {
		return this.#write(`d${slot}`, model.habits[slot].days);
	}

	// Bytes in the records (without the store's own overhead).
	usedBytes() {
		let bytes = 0;
		for (const key of this.#keys()) bytes += this.#read(key).length;
		return bytes;
	}

	wipe() {
		for (const key of this.#keys()) this.#store.delete(key);
	}

	// Fills the store with 256-byte blocks until a write fails: {bytes, keys, err}. With `keep`
	// they stay, and smaller blocks fill the last gap, so that the next write fails too.
	probe(keep) {
		let keys = 0;
		while (this.#probeBlock(keys, PROBE_BYTES)) keys++;
		const result = { bytes: keys * PROBE_BYTES, keys, err: -1 };
		if (keep) {
			let next = keys;
			for (let size = PROBE_BYTES / 2; size >= 1; size /= 2) while (this.#probeBlock(next, size)) next++;
		} else {
			for (let i = 0; i < keys; i++) this.#store.delete(`${PROBE_PREFIX}${i}`);
		}
		return result;
	}

	#probeBlock(i, size) {
		try {
			this.#store.write(`${PROBE_PREFIX}${i}`, new Uint8Array(size));
			return true;
		} catch {
			return false;
		}
	}

	#keys() {
		return Array.from(this.#store);
	}

	#read(key) {
		const buffer = this.#store.read(key);
		return buffer && new Uint8Array(buffer);
	}

	#write(key, bytes) {
		try {
			this.#store.write(key, bytes);
			return true;
		} catch {
			this.#onError(key, -1); // Pebble's store gives no code
			return false;
		}
	}
}
