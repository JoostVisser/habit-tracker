# 0014: The backup is readable text, made and read on the phone

- Status: accepted
- Date: 2026-12-28

## Decision

A backup of the watch's habits is plain text that a person can read and change: a line per month, with a
mark per day. The phone writes and reads it; the watch only sends its stored records. The settings page
shows the text, and the user keeps it where they like.

The format has a version in its first line. An app must go on reading version 1 for as long as people
have such texts.

## Why

- **The days are only on the watch,** and removing the app deletes them. A text can go in any note or
  e-mail, without a server or an account.
- **Days can be added or put right by hand,** also on a phone's keyboard.
- **A mistake is found where it is:** each line can be checked by itself, and a month has as many marks as
  days. The last line counts the habits and the lines, so a line that got lost on the way shows, and its
  days aren't taken for days without a mark. Someone who adds or removes a line by hand changes the
  number too.
- **Only the phone knows the text,** so the watch's storage can change without it, and a later backend can
  read the same text by itself.

## Rejected

- JSON: one lost comma while editing breaks all of it, and a level is hard to find in it.
- The stored bytes as base64: short, but nobody can read or change them, and they tie a backup to one
  version of the storage.
- Text made on the watch: larger messages, more of the watch's memory, and the format in C as well.
- A file: a settings page in the Pebble app can't save one.
