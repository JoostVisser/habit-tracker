# 0015: A restored backup goes to a second place in storage, and one write switches to it

- Status: accepted
- Date: 2026-12-28

## Decision

Every habit and its archive have two places in the watch's storage. The settings record (meta) says which
one is in use. A backup that is put back fills the other place, and its last write is meta, which switches
the place, the header and the id of what is stored at once. The place that isn't in use is emptied before an
import and at the next start after one.

This takes keys 50–59 and 20500 and up for good, and five more bytes in meta.

## Why

- **A restore replaces everything the user has,** in dozens of writes, over a connection that can
  drop and in an app that can close or lose power at any of them. With one write that decides, there is
  always either the old habits or the whole backup, and never a mix.
- **Nothing has to be put right afterwards.** Until that write a start finds the old habits as they were;
  after it only the leftovers have to go, and it doesn't matter when.
- **The phone can ask what happened.** The id in meta is the import's, so an answer that got lost doesn't
  leave the phone guessing.

## Rejected

- Writing over the habits in use, one by one: a stop halfway leaves a mix of old and new.
- A journal that is copied into the keys in use at the end: a copy that fails leaves half, and it has to be
  finished at a later start.
- Keeping the import in the watch's memory until all of it is there: ten habits with their archives don't fit.

## Consequences

- A build from before this one finds no habits after an import to the second place, and can make this one
  lose them (see Storage in the architecture).
- Without a readable meta, the place that has habits is used; when both have some, the storage counts as
  unreadable. An import therefore writes meta first when it can't be read.
