# Memory test, all banks

The test has finished, and the display shows `Test ok`: the built-in memory and all eight banks of the module are good.

> **The test overwrites the whole memory**, in every bank it tests: programs, reserve keys, and the routine that changes
> the bank. Never run it on a module whose contents you still need.

## Test again

In RUN mode, type:

```
X$="2.8"
CALL&7C01,X$
X$
```

The digits before the point are the passes, the digit after it is the number of banks:

| `X$` | Tests |
|---|---|
| `"2.8"` | Built-in memory and eight banks, two passes each. Takes about a minute |
| `"1.8"` | The same with one pass, about 36 seconds |
| `"2"` | All memory without changing the bank, for a computer without a module or with one that has no banks |

Set `X$` again before every `CALL`, because the result replaces it. The highest number of banks is 9. The `ON` key stops
the test.

## What it does

1. **Built-in memory**, before the banks, since it is the same for all of them. The display shows `Pass: 1`.
2. **Every bank in turn**, `Bank: 0 / Pass: 1` and so on. As in the first step, the test writes the values `&55`, `&AA`,
   `&FF` and `&00` to every byte and reads them back.
3. **Mark** (`Pass: Mark`). Each bank is filled with a number of its own.
4. **Check** (`Pass: Check`). Only when all banks are marked does the test read them again. Each must still hold its
   own number.

Steps 3 and 4 find banks that don't exist. If a module has fewer banks than you ask for, two bank numbers lead to the
same memory. Step 2 can't notice this, because that memory is good. But in step 3 the second mark overwrites the first,
and step 4 finds the wrong number.

## The result

| `X$` | Meaning |
|---|---|
| `Test ok` | No fault |
| `Fail B3 &1234` | Fault in bank 3, at the address `&1234`. In the built-in memory, the bank is `0` |
| `Bank mismatch: 0` | Bank 0 no longer holds its own number: another bank has overwritten it |
| `Break` | Stopped with `ON` |
| `Not run` | The number of passes was 0 |

After a fault, `PEEK` tells more:

| Address | Contents |
|---|---|
| `&7C03` | 0 good, 1 fault, 2 not run, 3 stopped, 4 bank mismatch |
| `&7C04`, `&7C05` | Bad address, high and low byte |
| `&7C06` | Expected value |
| `&7C07` | Value found |
| `&7C08` | Bank |

## How many banks does a module have?

The bank in `Bank mismatch` is the one that was overwritten, not the one that is missing. To find the real number,
ask for fewer banks until the result is `Test ok`. You can see this without a faulty module:

| Module | `X$` | Result | Reason |
|---|---|---|---|
| CE-1638 | `"1.8"` | `Test ok` | It has eight banks |
| CE-1638 | `"1.9"` | `Bank mismatch: 0` | The ninth bank is bank 0 again |
| CE-161 | `"1.2"` | `Bank mismatch: 0` | It has no banks: both numbers are the same memory |
| CE-163F | `"1.8"` | `Test ok` | Its banks 0 to 7 are RAM |
| CE-163F | `"1.9"` | `Fail B8 &0000` | Bank 8 is flash memory, which can't be written like this |

`Fail B0 &0000` right at the start usually means that there is no module that fills the first 16 KB.

## After the test

Type `NEW0` in PRO mode before you use BASIC again. To use the banks of the module, it needs its routine back: the
example *Memory module setup* installs it.
