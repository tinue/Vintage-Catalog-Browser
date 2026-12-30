# Trace quirk

The preset ends with `7993 00` in the display.

- `SST` goes on step by step. After the last one you are back in the program, at step 000.
- `BST` loses the display, but the printer goes on printing. `GTO 000` `LRN` leads back to the program.
- `RST` ends it.
