# Serial setup

Before the PC-1600 can exchange programs over its serial port `COM1:`, five commands have to set up the port. The
PC-1600 forgets most of these settings when you switch it off, so you would have to type them again and again.

This program is a sample that saves you the typing. Keep it on a RAM disk, for example on the card in slot 2 (`S2:`).
When you need the serial port, load and run it from there.

## Keep it on your card

You need a card in slot 2 that is formatted as a RAM disk. With the program in memory, type in RUN mode:

```
SAVE "S2:SETCOM"
```

In Calc-U-1600, you can also open **File ▸ Examples ▸ Serial setup**. It brings a card CE-1601M with the program on it,
as `COMM.BAS`, and puts the command that loads it on the F1 key. Use **Name & Save** to keep this card.

A new card in the slot can make the PC-1600 ask `NEW0?`, which clears the memory. So put the card in first, then load
the program.

## Use it

1. Save the program you are working on, because the next step replaces it in memory.
2. Load and start the setup:

   ```
   LOAD "S2:SETCOM",R
   ```

   It shows `SERIAL INIT`, and the port is ready until you switch the PC-1600 off. You can now load other programs.
3. To send a program, load it, start the receiver on the other computer, and type:

   ```
   SAVE "COM1:",A
   ```

4. To receive a program, type this and then start sending on the other computer:

   ```
   LOAD "COM1:"
   ```

   The received program replaces the one in memory. If nothing arrives for 30 seconds, you get `ERROR 142`.

`RUN "L"` is a shortcut for step 4 while the setup is still in memory. `RUN "S"` sends whatever is in memory together
with the setup: right after loading, that is only the setup itself, which is good for a first test.

On the other computer, Sharp-Data-Exchange sends and receives the programs. The help of Calc-U-1600 shows its commands
in the chapter on COM ports.

## Change it to your needs

| Line | Sets |
|---|---|
| 61010 | 9600 baud, 8 data bits, no parity, 1 stop bit, no XON/XOFF, no shift in/out |
| 61020 | The outputs RTS and DTR are always on |
| 61030, 61040 | Sending and receiving don't check the control lines (`28`) and give up after 30 seconds (`60`) |
| 61050 | A receive buffer of 4096 bytes |

The program is made for Calc-U-1600, whose port has no control lines. For a real PC-1600 on a cable with RTS and CTS,
change two lines, so that both sides can make the other one wait:

```
61020 OUTSTAT "COM1:"
61030 SNDSTAT "COM1:",24,60
```

These two lines follow the BASIC reference of the PC-1600. They were not tried on a real computer for this text.
