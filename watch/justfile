# watch/justfile
default:
    @just --list --unsorted

# Build for all target platforms
build:
    pebble build

# Build, then install on an emulator: just watch emulator gabbro
emulator platform="gabbro": build
    pebble install --emulator {{platform}}

# Build, then install on a paired phone: just watch phone 192.168.1.20
phone ip: build
    pebble install --phone {{ip}}
