#!/bin/sh
rm -rf iso_root
rm -rf sysroot
rm -rf roses.iso

(cd kernel && make clean)
(cd libc && make clean)