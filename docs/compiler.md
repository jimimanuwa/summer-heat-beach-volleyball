# The compiler

The game was built with SN Systems' `ee-gcc` **2.95.3-114** and the assembler `ps2eeas`, with

    -O2 -G8 -ffast-math -fno-common -g

## Evidence

- **Not CodeWarrior.** `mwccps2` R3.01 and R3.04 leave `nop` in delay slots and save `$ra` with `sd`. The game fills the slots, schedules the prologue and saves `$ra` with `sq`.
- **This version.** Reconstructed functions come out identical. 2.95.2-273a orders the prologue of `0x126e10` differently, and 2.95.3-136 saves `$ra` with `sd`.
- **`-ffast-math`.** Without it, `sqrtf` has a test for NaN, and `1 / sqrtf` does not use `rsqrt.s`.
- **`-fno-common`.** Globals without an initializer are in `.data` or `.sdata`, after the initialized data of the same file, and only `static` ones are in `.bss` and `.sbss`.
- **`-g`.** In GCC 2.95 it changes code, because line and block notes count in the loop pass and in the scheduler. One function shows it, `VB_Plyr_Init`: its natural form matches only with `-g`. No other function contradicts it.

Sony's libraries save `$ra` with `sd`: they were built with another compiler or other flags, and arrived ready-made.

## What `ps2eeas` shows about globals

It reads the file once. A small variable that the same file defines with an initializer is always reached through `$gp`. Any other is reached with `lui` and `$at`, except in a delay slot, where it goes through `$gp`. So the code of a function tells which file defines a variable.

The order of globals without an initializer is that of their first declaration, and the `extern` in a header counts.

## Habits that decided matches

A selection. Each was measured in this game, with the flags above.

### Branches and `switch`

- `if (Call() != 0) { printf(...); return 0; } return 1;` puts the `bnez` over the short path. The positive form swaps the blocks.
- `if (a > N) return 1; return 0;` gives `li; slt`. `return a > N;` gives `slti; xori`.
- `if (x < 0) return -1; return x;` gives `movn`. The conditional operator does not.
- `sltiu` in the tree of comparisons of a `switch` means that the variable is an `enum` without negative values. An `int` gives `slti`.
- A jump table that starts at 0 with entries for the default had an explicit `case 0:`.
- Separate comparisons for neighbouring values with one body mean that the body was written twice. Two `case` labels together become a range test.
- `return 0;` or `break;` in a big `switch` decides where repeated tails are merged.
- `if (a || b || c) return X; return Y;` gives one `li $v0,X` per delay slot. Separate `if`s merge them.
- `flag = FALSE; if (c) flag = TRUE;` allocates registers differently from `flag = c;`.
- Neighbouring `||` tests with constant masks merge into one `lw; andi`.
- A store in the delay slot of an ordinary branch runs on both paths, so it comes before the `if` in the source.

### Inline functions and macros

- The same constant in two registers, in two widths: a `static inline`. With a macro there is only one.
- Stores through `addiu $v0,$s0,N`: an inline with a pointer parameter. Stores straight to `N($sp)`: a macro or open code.
- `lui; addiu` of a base repeated at every use: an inline with its own `sRdr *rdr = &g_rdr`.
- `index * size` ahead of the base in an address: an inline, not a macro.
- A value stored before the next argument is loaded: a macro or separate statements, not an inline.
- A public `inline` function is emitted at the end of the file, and so marks where the file ends.
- A string of an unused `static inline` is still emitted: "StreamGetSource will appear here soon!" marks the files that include `stream.h`.

### Loops

- `while (c) { continue; }` repeats the exit test before the loop. `while (c) { }` on one line does not.
- An `int` or `u8` counter of an empty loop counts down. A `u32` counts up.
- A loop of one iteration that survives as `beqz` has an unsigned counter.
- A loop entered by a jump to its middle: `if (...) break;` is the first statement of the body.
- Loops with an index become pointer loops by themselves. The source does not need the pointer.
- `p = BASE; p += i;` keeps the constant and the shift in the loop. `&BASE[i]` is reduced.

### Variables, registers and the stack

- `x -= a; x += b;` and `x = x - a + b;` allocate registers differently, and so do `index = a - b; index += c;` and the single expression.
- Two loops, each with its own index and value, need separate locals.
- `count = 0;` after the first call, and not in the declaration, shortens the life of the variable.
- Only the spill slots differ: a copy of a variable is missing from the source, or the hash table of the GCSE pass has another size because instructions that later vanish are missing.
- Keeping a value in a local where the original repeats the expression is a common reason for a near match. Write the expression out.
- `$v0` and `$v1` swapped after a call: try `void` against `int` in the function called.

### Data and memory

- `memset(&x, 0, 8)` on an aligned object gives one `sd`.
- `memcpy` between two local structs gives `lq` and `sq`. Assignment does not.
- A run of stores of zero comes out rotated: the last one of the source is emitted first.
- An `extern` of 8 bytes or less counts as small data. Declare unknown structs with their real size.
- A `volatile` access never goes into a delay slot, so a global that appears in one is not `volatile`.
- `a[a.n] = x; a.n++;` reads `n` again. `a[a.n++] = x;` reuses it.

### Arithmetic

- `(n + 15) / 16 * 16` is the form used to align. The one with shifts gives other code for `n * 8`.
- `lui; ori 0xffff` for -1 instead of `li -1`: the comparison is unsigned.
- `x & 0xfffffffc` gives `lui; ori`. `~3` gives `li`.
- `flags -= BIT` gives `addiu`. `flags &= ~BIT` gives the mask.
- `-ffast-math` merges `x * 0.5f * K`. Separate multiplications mean an inline, or a variable in between.
- `width * 2 * height` is regrouped as `width * (height * 2)`.
