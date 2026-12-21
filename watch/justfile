# watch/justfile
default:
    @just --list --unsorted

# Build for all target platforms
build:
    pebble build

# Build, then install on an emulator: just watch emulator gabbro
emulator platform="gabbro": build
    tools/emu-lock pebble install --emulator {{platform}}

# Build, then install on a paired phone: just watch phone 192.168.1.20
phone ip: build
    pebble install --phone {{ip}}

# Run the watch tests (Node's test runner finds test/*.test.*)
test:
    node --test

# Play press sequence S1 on the gabbro emulator, log to <out>/logs: just watch emu-s1 spike/c
emu-s1 out:
    tools/emu-s1 {{out}}
