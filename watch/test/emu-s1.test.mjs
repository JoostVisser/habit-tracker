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
  assert.deepEqual(calls, ["build timing demo", "screenshot demo", "logs demo", "install demo", "build"]);
});

test("an emulator that can't start stops the script before the install", (t) => {
  const { calls, status, stderr } = runWithFailing(t, "screenshot");
  assert.notEqual(status, 0);
  assert.match(stderr, /screenshot failed/);
  assert.deepEqual(calls, ["build timing demo", "screenshot demo", "build"]);
});

test("a demo run that finishes leaves the normal app in build/", (t) => {
  const { calls } = runWithFailing(t, "nothing");
  assert.equal(calls.at(-2), "emu-button demo");
  assert.equal(calls.at(-1), "build");
});

// Runs emu-s1 for a demo build with a `pebble` whose given command fails; returns the commands
// it got, each with what it was built with.
function runWithFailing(t, command) {
  const dir = mkdtempSync(join(tmpdir(), "habitz-emu-s1-"));
  t.after(() => rmSync(dir, { recursive: true, force: true }));
  const callLog = join(dir, "calls");
  writeFileSync(
    join(dir, "pebble"),
    `#!/usr/bin/env bash
echo "$1\${HABITZ_TIMING:+ timing}\${HABITZ_DEMO_DAYS:+ demo}" >>"${callLog}"
if [ "$1" = ${command} ]; then
  echo "$1 failed" >&2
  exit 1
fi
if [ "$1" = logs ]; then exec sleep 60; fi
`,
  );
  chmodSync(join(dir, "pebble"), 0o755);
  const run = spawnSync(script, [join(dir, "out")], {
    encoding: "utf8",
    // HABITZ_OWN_EMU: no lock, so a real emulator session doesn't hold the test up.
    env: { ...process.env, PATH: `${dir}:${process.env.PATH}`, HABITZ_OWN_EMU: "1", HABITZ_DEMO_DAYS: "120" },
  });
  const calls = readFileSync(callLog, "utf8").trim().split("\n");
  return { calls, status: run.status, stderr: run.stderr };
}
