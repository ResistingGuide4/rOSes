#!/bin/sh
# Download and extract the latest Limine binary release.
curl -fL -o limine-binary.tar.gz https://github.com/Limine-Bootloader/Limine/releases/latest/download/limine-binary.tar.gz
gunzip < limine-binary.tar.gz | tar -xf -
rm limine-binary.tar.gz