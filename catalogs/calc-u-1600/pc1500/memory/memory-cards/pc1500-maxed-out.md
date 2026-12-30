# Maxed-out card

The display shows how much memory BASIC has found: `24576` bytes (24 KB) on the PC-1500, `28672` bytes (28 KB) on the
PC-1500A. It is the same card both times, with 22 KB. After `NEW0`, `MEM` shows 198 bytes less, because BASIC then keeps
an area for the reserve keys.

28 KB is all that BASIC can use on either computer. The card reaches it on the PC-1500A, but not on the PC-1500. Here is
why, and what a card for the PC-1500 would need.

## How a card is selected

All memory chips are connected to the same address and data lines. A chip may only answer when its own addresses are
meant, so each has a select input. The computer decodes the upper address lines and drives one select line for each
block of addresses:

| Line | Addresses | Size | PC-1500 | PC-1500A |
|---|---|---|---|---|
| `Y0` | `&0000`–`&3FFF` | 16 KB | Module | Module |
| `S0` | `&4000`–`&47FF` | 2 KB | Built-in RAM | Built-in RAM |
| `S1` | `&4800`–`&4FFF` | 2 KB | Module | Built-in RAM |
| `S2` | `&5000`–`&57FF` | 2 KB | Module | Built-in RAM |
| `S3` | `&5800`–`&5FFF` | 2 KB | Module | Module |
| `S4` | `&6000`–`&67FF` | 2 KB | Module | Module |
| `S5` | `&6800`–`&6FFF` | 2 KB | Not used | Module |

From `&7000` on, the addresses belong to the display and the system. So `&0000` to `&6FFF` is the most there can be:
28 KB. BASIC needs it in one piece, without a gap.

## The same pins, other addresses

The PC-1500A has more RAM built in, just where a module for the PC-1500 has its memory. So that the old modules still
fit, Sharp connected other select lines to the same pins of the module slot:

| Pin | PC-1500 | PC-1500A |
|---|---|---|
| 4 | `Y0` | `Y0` |
| 16 | `S1` | `S3` |
| 17 | `S2` | `S4` |
| 18 | `S3` | `S5` |
| 5 | `S4` | Not connected |

The card has 16 KB on pin 4 and 2 KB on each of the pins 16, 17 and 18. It doesn't know which computer it is in: its
last 6 KB simply move up by 4 KB.

| | PC-1500 | PC-1500A |
|---|---|---|
| Card, pin 4 | `&0000`–`&3FFF` | `&0000`–`&3FFF` |
| Built-in RAM | `&4000`–`&47FF` | `&4000`–`&57FF` |
| Card, pins 16 to 18 | `&4800`–`&5FFF` | `&5800`–`&6FFF` |
| Total | 24 KB | 28 KB |
| Still empty | `&6000`–`&6FFF`, 4 KB | Nothing |

## A card for the PC-1500 alone

**Pin 5 gives 2 KB more.** With another 2 KB on `S4`, the PC-1500 has 26 KB. In a PC-1500A, pin 5 is not connected, so
this part of the card has no use there. Its select input also needs a resistor that keeps it switched off, or the chip
may answer at any time. The rest of the card works as before.

**The last 2 KB have no pin.** The PC-1500 doesn't bring `S5` out to the slot. But the slot has all 16 address lines, so
a card can decode the addresses itself instead of waiting for a select line. Such a card has 26 KB:

- 16 KB at `&0000`–`&3FFF`, selected by `Y0` as before
- 10 KB at `&4800`–`&6FFF`, selected by a decoder on the card

Together with the 2 KB built in, this is the full 28 KB on the PC-1500.

**This card must not go into a PC-1500A.** It always answers at `&4800`–`&57FF`, where the PC-1500A has its own RAM. Two
chips would then drive the data lines at the same time. The data read there can't be relied on, and the chips may be
damaged. With select lines this can't happen: the computer never sends a module the line of its own RAM.

## One card for both, with a jumper

The two computers differ only in the 4 KB at `&4800`–`&57FF`. A jumper on the card can switch this part on or off:

| Jumper | Card answers at | Card's memory in use | Total |
|---|---|---|---|
| PC-1500 | `&0000`–`&3FFF`, `&4800`–`&6FFF` | 26 KB | 28 KB |
| PC-1500A | `&0000`–`&3FFF`, `&5800`–`&6FFF` | 22 KB | 28 KB |

Set the jumper before you plug in the card. The wrong position has different effects:

- **PC-1500 position in a PC-1500A:** the collision described above.
- **PC-1500A position in a PC-1500:** harmless, but there is a gap at `&4800`. BASIC stops there and finds only 18 KB.

## What was tried

None of these cards exists. The card of this example and the others were tried as module definitions in Calc-U-1600,
which gave the totals above. Calc-U-1600 doesn't show the collision: there, the card for the PC-1500 seems to work in
the PC-1500A too. This page explains the principle and is not a construction plan. For example, a real card must also
look at pin 6 (`DME0`) wherever it doesn't use one of the `S` lines, or it answers in the computer's second address
space as well.
