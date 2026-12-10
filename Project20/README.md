# Final C Project: Snake

Console-based Snake game in C for Windows built with Visual Studio.

## Platform and Dependencies
* **OS:** Windows
* **Compiler / IDE:** Microsoft Visual Studio (MSVC, C11/C17)
* **Dependencies:** C standard library (`stdio.h`, `stdlib.h`, `string.h`, `time.h`) and Windows headers (`windows.h`, `conio.h`)

## Build and Run
1. Open the solution or project in Visual Studio (`Debug`, `x64`).
2. Build the project: `Ctrl+Shift+B`.
3. Run without debugging: `Ctrl+F5`.

**Test mode.** Run the exe with the argument `--test` (Visual Studio: Project Properties -> Debugging -> Command Arguments = `--test`, or `Project20.exe --test` in a terminal). It uses the same game logic on a tiny 4x3 board (12 cells), so the full-board win, food placement on a nearly full board and entering the vacated tail cell can be shown in seconds. The menu shows `[TEST MODE]`, and the high score is **not** saved in this mode.

The game draws Unicode block characters, so use a UTF-8 capable console font (Windows Terminal or the default console with Consolas / Cascadia).

## Controls
* **Menu:** `1` — slow start speed, `2` — fast start speed, `X` — exit.
* **In game:** `WASD` or Arrow keys — move, `P` — pause/resume, `X` — exit.
* **Speed:** the step delay starts at 150 ms (slow) or 90 ms (fast); every 5 eaten items it shrinks by about 6%, down to a lower limit of 70 ms.
* **Game Over / Win:** `R` — restart with the same starting speed, `M` — return to menu, `X` — exit.

## Main Data Structures
* `State`, `Dir` (`enum`) — game states and movement directions.
* `Pos` (`struct`) — grid coordinates (`x`, `y`).
* `Snake` (`struct`) — heap-allocated array of body segments (`malloc`/`realloc`/`free`), current length, capacity, direction, and per-step turn guard flag.
* `Game` (`struct`) — main game state struct, allocated on the heap by `game_create` (`calloc`, NULL-checked), passed to all functions by pointer and released by `game_destroy`.
* Create/destroy pairs: `game_create` / `game_destroy`, `snake_create` / `snake_destroy` (also used on every restart).

## Contribution Table
| Member | Implemented Functions / Modules | Tests Performed |
| :--- | :--- | :--- |
| Daniel Cox | Structs and enums, dynamic segment array (`snake_create`, `grow_snake`, `snake_destroy`), collision checks, food spawning, step update logic | Growth and `realloc` doubling, 180-degree turn prevention on fast inputs, wall and self-collision, moving into vacated tail cell, full-board win |
| Nichita Bagaudinov | Input handling (`input`), game states (`MENU`, `PLAYING`, `PAUSED`, `GAME_OVER`, `WIN`), speed selection and progression, persistent high score (`load_best`, `save_best`), game lifecycle (`game_create`, `game_destroy`), `--test` mode, rendering (`draw`), `main` | Starting speeds (`1`/`2`), pause (`P`), restart (`R`), menu (`M`), score file persistence (missing/malformed file), test mode (`--test`), memory checks |

## Test Checklist
* Automatic grid movement at a controlled interval and controls via `WASD` or Arrow keys without `Enter` — PASS.
* Prevention of direct 180-degree turns, including multiple key presses between movement steps — PASS.
* Heap-allocated segment array with capacity doubling via `realloc`, growth by one segment preserving order, and memory cleanup on restart and exit — PASS.
* Food placed inside the playable grid, never on the snake, and win state triggered when no free cells remain — PASS.
* Wall collision and self-collision detected; moving into the old tail cell allowed when the tail vacates it on that tick without growth — PASS.
* Score incremented per food item, displayed clearly, and best score saved/reloaded safely even when the file is missing or malformed — PASS.
* Start menu, pause/resume, game-over/win screen, full restart without relaunching, two starting speeds, and speed increase with a lower delay bound — PASS.

## Memory Check
**TODO before submission:** run the game under AddressSanitizer and paste the real output here.
1. Visual Studio Installer -> Modify -> Individual components -> install **C++ AddressSanitizer**.
2. Project Properties -> C/C++ -> General -> *Enable Address Sanitizer* = Yes (`/fsanitize=address`); Linker -> Debugging -> generate debug info; Linker -> General -> *Enable Incremental Linking* = No.
3. Run with `--test`, do several restarts (`R`, `M`, new speed), eat enough food to trigger `realloc` (more than 4 items), then exit with `X`.
4. Paste the console/Output-window result below (leak report or "no errors").

Result: _(paste here)_
