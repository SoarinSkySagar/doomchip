#!/bin/bash
# Flash a UF2 to the Dabao and start it.
#
#   tools/flash.sh firmware/doom/build/doom.uf2
#
# Hold PROG while plugging the board in (bootwait is off). The script waits for
# the BAOCHIP drive, lets it settle, writes the file in small synchronous chunks,
# checks the kernel log for USB resets, then unmounts: the bootloader commits the
# image and boots it when the drive goes away.
#
# Now and then the host resets the board a few seconds after it appears, which
# kills the write (and the bootloader then boots a half-written image). When that
# happens the script says so and waits for the next PROG plug-in to try again.
set -u
UF2=${1:?usage: flash.sh file.uf2}
MNT=/media/$USER/BAOCHIP
SETTLE=6       # seconds to let the new drive settle before writing
ATTEMPTS=3

size=$(stat -c %s "$UF2")
for attempt in $(seq 1 $ATTEMPTS); do
    echo "attempt $attempt/$ATTEMPTS: waiting for the BAOCHIP drive (hold PROG while plugging the board in)..."
    for _ in $(seq 1 600); do mountpoint -q "$MNT" && break; sleep 1; done
    mountpoint -q "$MNT" || { echo "no BAOCHIP drive after 10 minutes"; exit 1; }
    since=$(date '+%Y-%m-%d %H:%M:%S')
    sleep $SETTLE
    if ! mountpoint -q "$MNT"; then
        echo "the drive went away while settling (USB reset); replug with PROG held"
        continue
    fi
    DEV=$(findmnt -n -o SOURCE "$MNT")

    echo "writing $size bytes in 16 KiB synchronous chunks..."
    if dd if="$UF2" of="$MNT/$(basename "$UF2")" bs=16k oflag=sync status=none && sync &&
       ! journalctl -k --since "$since" --no-pager 2>/dev/null | grep -q -i "reset high-speed USB device"; then
        echo "write ok, no USB resets"
        sleep 2
        if mountpoint -q "$MNT"; then
            udisksctl unmount -b "$DEV" >/dev/null && echo "unmounted the drive"
        fi
        # The bootloader sometimes starts the firmware after the unmount and
        # sometimes keeps waiting; check instead of assuming.
        for _ in $(seq 1 8); do
            lsusb | grep -q 1d50:6196 || { echo "the board left the bootloader: the new firmware is starting"; exit 0; }
            sleep 1
        done
        echo "the image is written, but the board is still in its bootloader:"
        echo ">>> press PROG once (keep it plugged in) to start the new firmware"
        exit 0
    fi
    echo "WRITE FAILED (the board was reset by the host mid-write):"
    journalctl -k --since "$since" --no-pager 2>/dev/null | grep -i -E "reset|disconnect" | tail -3
    echo "the board may now boot a broken image: unplug it and plug it in again with PROG held"
    for _ in $(seq 1 60); do mountpoint -q "$MNT" || break; sleep 1; done
done
echo "giving up after $ATTEMPTS attempts"
exit 1
