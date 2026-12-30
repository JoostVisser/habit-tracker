// tools/emu-s1 with a fake `pebble` in place of the tool: the order of its commands, and what
// it does when the emulator can't start. The press sequence itself needs the real emulator.
import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import { chmodSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { test } from "node:test";

const script = join(import.meta.dirname, "..", "tools", "emu-s1");

test("the emulator is up before the logger and the install start", (t) => {
  // The install fails, to end the script there.
  const { calls } = runWithFailing(t, "install");
  const settings = " timing demo slow";
  const session = ["build", "screenshot", "logs", "install"].map((name) => name + settings);
  assert.deepEqual(calls, [...session, "build"]);
});

test("an emulator that can't start stops the script before the install", (t) => {
  const { calls, status, stderr } = runWithFailing(t, "screenshot");
  assert.notEqual(status, 0);
  assert.match(stderr, /screenshot failed/);
  assert.deepEqual(calls, ["build timing demo slow", "screenshot timing demo slow", "build"]);
});

test("a run that finishes leaves the normal app in build/", (t) => {
  const { calls } = runWithFailing(t, "nothing");
  assert.equal(calls.at(-2), "emu-button timing demo slow");
  assert.equal(calls.at(-1), "build");
});

test("the emulator is the Round 2's, or that of the platform asked for", (t) => {
  assert.deepEqual(emulators(runWithFailing(t, "nothing")), ["gabbro"]);
  assert.deepEqual(emulators(runWithFailing(t, "nothing", ["emery"])), ["emery"]);

  // Every command but the builds names one.
  function emulators({ args }) {
    const session = args.filter((line) => !line.startsWith("build"));
    return [...new Set(session.map((line) => line.match(/--emulator (\S+)/)?.[1]))];
  }
});

// Runs emu-s1, with everything the wscript reads set in the caller's environment, and a
// `pebble` whose given command fails; returns the commands it got, each with the settings it saw.
function runWithFailing(t, command, extra = []) {
  const dir = mkdtempSync(join(tmpdir(), "habitz-emu-s1-"));
  t.after(() => rmSync(dir, { recursive: true, force: true }));
  const callLog = join(dir, "calls");
  const argLog = join(dir, "args");
  writeFileSync(
    join(dir, "pebble"),
    `#!/usr/bin/env bash
echo "$1\${HABITZ_TIMING:+ timing}\${HABITZ_DEMO_DAYS:+ demo}\${TWEEN_MS:+ slow}" >>"${callLog}"
echo "$*" >>"${argLog}"
if [ "$1" = ${command} ]; then
  echo "$1 failed" >&2
  exit 1
fi
if [ "$1" = logs ]; then exec sleep 60; fi
`,
  );
  chmodSync(join(dir, "pebble"), 0o755);
  const run = spawnSync(script, [join(dir, "out"), ...extra], {
    encoding: "utf8",
    // HABITZ_OWN_EMU: no lock, so a real emulator session doesn't hold the test up.
    env: {
      ...process.env,
      PATH: `${dir}:${process.env.PATH}`,
      HABITZ_OWN_EMU: "1",
      HABITZ_DEMO_DAYS: "120",
      HABITZ_TIMING: "1",
      TWEEN_MS: "12000",
    },
  });
  const calls = readFileSync(callLog, "utf8").trim().split("\n");
  const args = readFileSync(argLog, "utf8").trim().split("\n");
  return { calls, args, status: run.status, stderr: run.stderr };
}
