# RAM disk of the PC-1475

The PC-1475 can use a RAM card as a disk: programs are saved on it and loaded from it by name, without a floppy drive.
The disk is called `F:`.

Of all the SC61860 models in Calc-U-1600, only the PC-1475 has a RAM disk, and only the PC-1475 takes a card of 64 KB.
The PC-1360 also has two slots, but no RAM disk, and its largest card has 32 KB. Among Sharp's other computers, the
PC-1280 takes the 64 KB card too. Calc-U-1600 doesn't have that model.

## What a 64 KB card is good for

Sharp's card of 64 KB is the CE-2H64M. For the PC-1475, Sharp lists it only as a RAM disk, not as memory.

As memory, a card counts for 32 KB at most, because BASIC sees only the first half of a larger one. The other half of a
64 KB card would be wasted. As a RAM disk, the ROM switches between the two halves and uses the whole card.

| Card | As memory in slot 1, `MEM` | As the RAM disk in slot 2, `DSKF 3` |
|---|---|---|
| 32 KB | 31134 bytes | 28160 bytes |
| 64 KB | 31134 bytes | 58624 bytes |

So the best place for the 64 KB card is slot 2, with a 32 KB card as memory in slot 1. This example is set up that way.
The RAM disk is always the card in slot 2.

## What the example has done

- `SET MEM "1"` keeps programs and variables on the card in slot 1. Slot 2 is free for the disk.
- `INIT "F:"` makes the card in slot 2 a RAM disk. This erases the card.
- `DSKF 3` shows the free space of the disk: `58624.`

## Save and load a program

1. Press `BASIC` for PRO mode and type a small program:

   ```
   10 PRINT "HI"
   ```

2. Press `BASIC` again for RUN mode and save the program:

   ```
   SAVE "F:HI"
   ```

3. List the disk with `FILES "F:"`. It shows `HI      .BAS` and waits: press `ENTER` to go on.
4. Go to PRO mode and erase the memory with `NEW`. `LIST` shows nothing now.
5. Get the program back with `LOAD "F:HI"`. `LIST` shows it again.

## More memory instead of a disk

`SET MEM "B"` joins both cards to one memory. With 32 KB or 64 KB cards in both slots, `MEM` then shows 63902 bytes:
again 32 KB of each card. **This erases the card in slot 2, with all files on it.** There is no RAM disk then, and
`INIT "F:"` gives `ERROR 9`.
