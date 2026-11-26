#!/bin/sh
set -e
. ./iso.sh

qemu-system-x86_64 -s -S -cdrom image.iso