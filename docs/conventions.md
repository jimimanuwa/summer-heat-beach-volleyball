# Conventions of the source

The goal is source that a programmer of the original team could have written, and that gives the original bytes. Equal bytes prove that the source is faithful, not that it is readable. Source that reaches the bytes through a trick is not accepted as a match.

`./dc build` prints two numbers for this reason: *matched under the rules* and *bytes matched*. The first leaves out every function with a finding of `./dc rules`.

## Language and layout

- C, in the dialect of GCC 2.95 (gnu89): declarations at the top of a block; `//` comments and `inline` are fine.
- K&R braces, 4 spaces, up to 110 columns, `if (cond) {`, the `*` next to the name.
- Each file starts with `// name.c -- purpose`.
- A function whose body has more than three lines has a short comment above it that says what it does.
- The functions of a file are in the order of their addresses.

## Names

| Item | Form |
|---|---|
| Function | `Module_VerbNoun`: `Mem_Malloc`, `Path_PlayCtrl_SetFrame` |
| Struct | prefix `s`: `sResFileRef`, `sInput` |
| Member, local, parameter | `lowerCamel` |
| Constant, macro | `UPPER_SNAKE` |
| Global | `g_lowerCamel` |
| Still unknown | function `func_00123456`, global `D_00123456`, member `unk1C` (offset in hex), parameter `unkArgN` |

Comments say where a name comes from when it matters: `(invented name)` for one made up from what the code does, `(prototype name)` for one from the debug information of the April 2003 prototype. A placeholder is better than a name that promises more than the code shows.

`config/symbols.txt` has one name per address. An address inside a declared object is a member of it, not a new global. Renaming a symbol can change the compiled code, because the compiler hashes names, so rebuild after each batch.

## Markers

**`// MATCH-PENDING: reason`**, inside a function. The bytes are right, but something in the source is a guess that they cannot confirm. The comment says what is certain and what is not. The function is not counted as matched under the rules.

**`// ORIGINAL-ASM: function`**, before a function written as assembly at file scope. It was assembly in the original too: it has instructions, or an alignment, that the compiler never gives. These are compared like the others and counted apart. The list is closed at 15; another one needs that kind of evidence.

**`// CFLAGS: ...`** in a file gives it other compiler flags.

## Assembly inside C

Only for instructions that no C gives, through a fixed list of helpers: `DEBUG_BREAK()` (`debug.h`), `ExitHandler()` (`sdk/eekernel.h`), `SYNC_MEMORY()` (`sync.h`), and the `VU0_LOAD_...`, `VU0_PART_...` and `VU0_LIGHT_...` macros (`vu0asm.h`). `./dc rules` rejects any other.

## What `./dc rules` rejects

- `extern` outside a header, and offset arithmetic behind a cast that is then dereferenced.
- Code that is there only to move bytes: empty blocks, constant `if`s, `do { } while (0)` outside a macro, `* 1`, `+ 0`, assignments of a variable to itself.
- `volatile` without a `// volatile: evidence` note.
- Members invented as padding, unless the prototype has the same name.
- Inline assembly that is not in the list above.

## The linked executable

`./dc link` builds the whole file from the compiled objects and `config/link.txt`, whose format is described at the top of `tools/link.c`. No address of the retail places a file, except the end of a copied block. A `block` exists only where something is missing from the source, and has to say what it is.

If `./dc gate` fails only on the linked executable, `./dc link` shows where: `MOVED` and `DIFF` usually mean that a variable changed its size, its place, or whether it is `static`.
