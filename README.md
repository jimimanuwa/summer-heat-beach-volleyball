# Summer Heat Beach Volleyball (USA) - PlayStation 2 decompilation

A matching decompilation of the game's code: C source that, built with the compiler the game used, gives the same bytes as the retail executable, function by function.

    SLUS_206.34  SHA-1 763713a369883def7ab140433697f85ee61f778b

This is an unofficial project, not affiliated with or endorsed by Acclaim, Sony or anyone else involved in the game. **The repository contains no executable and no assets.** You need your own copy of the game, and nothing can be verified or linked without it.

## Status

| Part | State |
|---|---|
| Functions of the game, in C | 3,958 of 3,958 have the bytes of the retail |
| Of those, with source accepted in review | 3,947. The other 11 carry a `MATCH-PENDING` comment: the bytes are right, but they do not prove that the source is the original one, and the comment says what is a guess |
| Functions written in assembly in the original | 15 of 15, kept as assembly and marked `ORIGINAL-ASM` |
| Microprograms of the vector units | reconstructed as commented assembly (`src/rdr/*.dsm`, `*.vsm`) |
| Sony's libraries and start-up code | **not decompiled**. Copied from your executable when linking |
| `PS2VB.IRX`, the game's module for the I/O processor | not part of this project |

The build also links the whole executable, and the result is identical to the retail file. This is where its 3,738,704 bytes come from:

| Origin | Bytes |
|---|---|
| Source in this repository | 2,599,096 |
| Made by the linker (headers, tables, section names) | 96,476 |
| Alignment | 8,334 |
| Copied from your executable: Sony's libraries | 237,756 |
| Copied from your executable: the pictures shown while the game starts | 796,912 |
| Copied from your executable: values that only the original objects had | 118 |
| Copied from your executable: zeros whose owner is unknown | 12 |

## Building

The compiler is a Windows program, and so far the project has only been built on Windows, in Git Bash with [MSYS2](https://www.msys2.org)'s UCRT64 `gcc`. `git` and `perl` are needed too.

1. Copy `SLUS_206.34` from your disc (USA release, with the SHA-1 above) to `orig/SLUS_206.34`.
2. Download [`ee-gcc2.95.3-114.tar.gz`](https://github.com/decompme/compilers/releases/download/compilers/ee-gcc2.95.3-114.tar.gz) from [decompme/compilers](https://github.com/decompme/compilers) and extract it to `tools/cc/ee-gcc2.95.3-114`.
3. Put `ee-dvp-as.exe` and `ee-objdump.exe` (GNU binutils 2.10 for the PS2, which came with the development tools of the time), with the `cygwin1.dll` they need, in `tools/cc/dvpasm`, or set `DVPASM` to their folder.
4. Run `./dc gate`. It rebuilds everything, checks the SHA-1 twice (the functions written over the retail image, and the executable linked from nothing), and ends with a line that starts with `GATE OK`. The git tree has to be clean.

`orig/`, `tools/cc/` and `build/` are ignored by git. Keep them out of commits.

## Layout

| Path | Contents |
|---|---|
| `src/` | The game, one folder per module. The first line of each file says what it is for |
| `src/game/`, `src/player/`, `src/ball/`, `src/court/` | Matches, tutorials and beach games; the players and their AI; the ball; the court and its effects |
| `src/feck/`, `src/setup/`, `src/hud/` | Menus and the games hidden in them; tour, arcade and profile; what is drawn over the picture |
| `src/rdr/` | The renderer, with the microprograms of the vector units |
| `src/mpeg/` | The movie player, which the game built on a sample of Sony's SDK |
| `include/`, `include/sdk/` | Headers of the game; declarations of the Sony functions and registers that it uses |
| `config/symbols.txt` | Address of every named function and variable |
| `config/functions.csv`, `config/units.csv` | Every function of the executable; ranges that are certainly one source file |
| `config/link.txt` | Sections, link order, and the blocks copied from the retail |
| `config/ps2vb_symbols.txt` | Files and functions listed in the debug information of `PS2VB.IRX` |
| `tools/` | Comparison, linking and search tools, run through `./dc` |
| `docs/conventions.md` | Names, markers and rules of the source |
| `docs/compiler.md` | How the compiler was identified, and the habits of it that decided matches |

## Commands

| Command | What it does |
|---|---|
| `./dc build` | Compiles everything, compares it and checks the rules of the source |
| `./dc match <unit>` | The same for one file |
| `./dc diff <function> [context]` | Compiled code beside the retail's; with a context, only the differences |
| `./dc disasm <function or address>` | Annotated assembly of the retail |
| `./dc xref <name or address>` | What calls, reads or writes it |
| `./dc try <file.c> <function>` | Scores many forms of a function, written as `{{a\|\|b}}` in a copy of its file |
| `./dc link` | Links the executable and reports where each byte comes from |
| `./dc gate` | The full check described above |

`./dc` alone lists the rest.

## Where the names come from

The retail executable has no symbols. Most names were invented from what the code does. Those marked `(prototype name)` come from the debug information of a prototype of 14 April 2003, which is seven weeks older than the retail and was used as evidence, never as proof. The prototype is not included, and the build does not need it. `src/mpeg/` keeps the names of Sony's sample.

## Contributing

Better names, comments and types are welcome, and so is evidence that settles one of the 11 `MATCH-PENDING` functions. Read `docs/conventions.md` first. Before sending a change, commit it and run `./dc gate`: it must print `GATE OK`. Never add the executable, the compiler or anything extracted from the disc.

## Credits and license

- [decomp.me](https://decomp.me) and [decompme/compilers](https://github.com/decompme/compilers), for keeping the compiler available.
- The source was reconstructed with the help of LLM agents (Claude), and checked against the retail by the tools in this repository.

`LICENSE.tools` (MIT) covers `dc`, `tools/`, `docs/` and this README only. The game's code belongs to its rights holders, and no license is given for it.
