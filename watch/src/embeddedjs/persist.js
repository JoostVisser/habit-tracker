// Reads and writes the model in device.keyValue. The records are in store.js.
//
// Pebble's store throws on any error; nothing here does. A failure goes to onError(key, code)
// and the app goes on: the change stays in memory, and the next save writes everything again.

import { SLOTS, decodeHabit, decodeMeta, emptyModel, encodeHabit, encodeMeta } from "./store.js";

const PROBE_BYTES = 256;
const PROBE_PREFIX = "p";
const FAILED = -1; // Pebble's store gives no code of its own
export const DAMAGED = -2;

export default class Persist {
	#store; // undefined when it can't be used: then nothing is read or overwritten
	#onError;
	#behind = false; // a write failed or a record is damaged: the stored records may not fit together
	#unread = false; // a read failed, which says nothing about the record itself

	constructor(onError) {
		this.#onError = onError;
		this.#try("open", () => (this.#store = device.keyValue.open({ path: "habitz", format: "buffer" })));
	}

	get behind() {
		return this.#behind;
	}

	// The stored model, or null when there is none (the first launch) or it can't be listed.
	// Without its meta the habits stay (the days count as up to today: their real date is lost),
	// and without its days a habit stays. A habit whose own record is damaged is dropped.
	// After a failed read nothing is written any more, so what is stored survives until a restart.
	load(today) {
		const keys = this.#keys();
		if (!keys) {
			this.#store = undefined;
			return null;
		}
		const meta = decodeMeta(this.#read("meta"));
		if (!meta) {
			if (!this.#unread && !keys.some((key) => key.startsWith("h"))) return null;
			this.#damaged("meta");
		}
		const model = emptyModel(meta?.anchor ?? today);
		model.font = meta?.font ?? 0;
		for (let slot = 0; slot < SLOTS; slot++) {
			if (meta ? meta.mask & (1 << slot) : keys.includes(`h${slot}`)) model.habits[slot] = this.#loadHabit(slot);
		}
		if (this.#unread) this.#store = undefined;
		return model;
	}

	// Empty slots go first, to make room.
	saveAll(model) {
		let ok = true;
		for (let slot = 0; slot < SLOTS; slot++) if (!model.habits[slot]) ok = this.#writeSlot(model, slot) && ok;
		for (let slot = 0; slot < SLOTS; slot++) if (model.habits[slot]) ok = this.#writeSlot(model, slot) && ok;
		return this.#done(this.#write("meta", encodeMeta(model)) && ok);
	}

	saveFont(model) {
		return this.#behind ? this.saveAll(model) : this.#done(this.#write("meta", encodeMeta(model)));
	}

	saveSlots(model, slots) {
		if (this.#behind) return this.saveAll(model);
		let ok = true;
		for (const slot of slots) ok = this.#writeSlot(model, slot) && ok;
		return this.#done(this.#write("meta", encodeMeta(model)) && ok);
	}

	saveDays(model, slot) {
		return this.#behind ? this.saveAll(model) : this.#done(this.#write(`d${slot}`, model.habits[slot].days));
	}

	// Bytes in the records (without the store's own overhead).
	usedBytes() {
		let bytes = 0;
		for (const key of this.#keys() ?? []) bytes += this.#read(key)?.length ?? 0;
		return bytes;
	}

	wipe() {
		for (const key of this.#keys() ?? []) this.#delete(key);
	}

	// Fills the store with 256-byte blocks until a write fails: {bytes, keys, err}. With `keep`
	// they stay, and smaller blocks fill the last gap, so that the next write fails too.
	probe(keep) {
		let keys = 0;
		while (this.#probeBlock(keys, PROBE_BYTES)) keys++;
		const result = { bytes: keys * PROBE_BYTES, keys, err: FAILED };
		if (keep) {
			let next = keys;
			for (let size = PROBE_BYTES / 2; size >= 1; size /= 2) while (this.#probeBlock(next, size)) next++;
		} else {
			for (let i = 0; i < keys; i++) this.#delete(`${PROBE_PREFIX}${i}`);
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

	#loadHabit(slot) {
		const days = this.#read(`d${slot}`);
		const habit = decodeHabit(this.#read(`h${slot}`), days);
		if (!habit) this.#damaged(`h${slot}`);
		else if (habit.days !== days) this.#damaged(`d${slot}`);
		return habit;
	}

	#damaged(key) {
		this.#behind = true;
		this.#onError(key, DAMAGED);
	}

	#writeSlot(model, slot) {
		const habit = model.habits[slot];
		if (habit) return this.#write(`h${slot}`, encodeHabit(habit)) && this.#write(`d${slot}`, habit.days);
		return this.#delete(`h${slot}`) && this.#delete(`d${slot}`);
	}

	#done(ok) {
		this.#behind = !ok;
		return ok;
	}

	// All keys, or undefined when the store can't be read.
	#keys() {
		let keys;
		this.#try("keys", () => (keys = Array.from(this.#store)));
		return keys;
	}

	#read(key) {
		let buffer;
		if (!this.#try(key, () => (buffer = this.#store.read(key)))) this.#unread = true;
		return buffer && new Uint8Array(buffer);
	}

	#write(key, bytes) {
		return this.#try(key, () => this.#store.write(key, bytes));
	}

	#delete(key) {
		return this.#try(key, () => this.#store.delete(key));
	}

	#try(key, action) {
		try {
			action();
			return true;
		} catch {
			this.#onError(key, FAILED);
			return false;
		}
	}
}
