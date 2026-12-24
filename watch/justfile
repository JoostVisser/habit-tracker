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

# Build with demo habits, 60 to 1500 days of them, into build/demo.pbw; build/watch.pbw is the normal app again, or gone if that build fails
build-demo days="120":
    HABITZ_DEMO_DAYS={{days}} pebble build
    mv build/watch.pbw build/demo.pbw
    pebble build

# Replace the emulator's habits with demo habits: just watch emulator-demo [days]
emulator-demo days="120": (build-demo days)
    tools/emu-lock pebble install --emulator gabbro build/demo.pbw

# Replace the habits on the watch, all their days too, with demo habits: just watch phone-demo 192.168.1.20 [days]
phone-demo ip days="120": (build-demo days)
    pebble install --phone {{ip}} build/demo.pbw
