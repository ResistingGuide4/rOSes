#!/bin/sh
set -e
. ./iso.sh

qemu-system-x86_64 -no-reboot -no-shutdown -s -S -d int,cpu_reset,guest_errors -D qemu.log -cdrom roses.iso