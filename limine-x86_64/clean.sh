#!/bin/sh
rm -rf iso_root
rm -rf roses.iso

(cd kernel && make clean)
(cd libc && make clean)