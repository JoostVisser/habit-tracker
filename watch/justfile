# watch/justfile
default:
    @just --list --unsorted

# Build for the Round 2 (gabbro)
build:
    pebble build

# Build, then install on an emulator: just watch emulator
emulator: build
    tools/emu-lock pebble install --emulator gabbro

# Build, then install on a paired phone: just watch phone 192.168.1.20
phone ip: build
    pebble install --phone {{ip}}

# Run the watch tests, after fetching the npm packages if they are missing: Node (test/*.test.*), then the C modules on this machine
test:
    [ -d node_modules ] || npm ci --ignore-scripts
    node --test
    tools/host-tests

# Play press sequence S1 on the gabbro emulator, log to <out>/logs: just watch emu-s1 build/s1
emu-s1 out:
    tools/emu-s1 {{out}}
