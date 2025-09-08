#!/bin/bash
set -euo pipefail

export INITRD=/home/michael/azurix/initrd.cpio

make clean
make INITRD="$INITRD"
make run INITRD="$INITRD"