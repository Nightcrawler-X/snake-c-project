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

## Controls
* **Menu:** `1` — slow start speed, `2` — fast start speed, `X` — exit.
* **In game:** `WASD` or Arrow keys — move, `P` — pause/resume, `X` — exit.
* **Game Over / Win:** `R` — restart with the same starting speed, `M` — return to menu, `X` — exit.

## Main Data Structures
* `State`, `Dir` (`enum`) — game states and movement directions.
* `Pos` (`struct`) — grid coordinates (`x`, `y`).
* `Snake` (`struct`) — heap-allocated array of body segments (`malloc`/`realloc`/`free`), current length, capacity, direction, and per-step turn guard flag.
* `Game` (`struct`) — main game state struct passed to functions by pointer.

## Contribution Table
| Member | Implemented Functions / Modules | Tests Performed |
| :--- | :--- | :--- |
| Daniel Cox | Structs and enums, dynamic segment array (`init_snake`, `grow_snake`, `free_snake`), collision checks, food spawning, step update logic | Growth and `realloc` doubling, 180-degree turn prevention on fast inputs, wall and self-collision, moving into vacated tail cell, full-board win |
| Nikita Bagaudinov | Input handling (`input`), game states (`MENU`, `PLAYING`, `PAUSED`, `GAME_OVER`, `WIN`), speed selection and progression, persistent high score (`load_best`, `save_best`), rendering (`draw`), `main` | Starting speeds (`1`/`2`), pause (`P`), restart (`R`), menu (`M`), score file persistence (missing/malformed file), memory checks |

## Test Checklist
* Automatic grid movement at a controlled interval and controls via `WASD` or Arrow keys without `Enter` — PASS.
* Prevention of direct 180-degree turns, including multiple key presses between movement steps — PASS.
* Heap-allocated segment array with capacity doubling via `realloc`, growth by one segment preserving order, and memory cleanup on restart and exit — PASS.
* Food placed inside the playable grid, never on the snake, and win state triggered when no free cells remain — PASS.
* Wall collision and self-collision detected; moving into the old tail cell allowed when the tail vacates it on that tick without growth — PASS.
* Score incremented per food item, displayed clearly, and best score saved/reloaded safely even when the file is missing or malformed — PASS.
* Start menu, pause/resume, game-over/win screen, full restart without relaunching, two starting speeds, and speed increase with a lower delay bound — PASS.

## Memory Check
AddressSanitizer (`/fsanitize=address`) was not enabled in the current Visual Studio installation on Windows. Dynamic memory management (`malloc`, `realloc` with capacity doubling and `NULL` check, and `free_snake` on restart and program exit) was verified across gameplay, growth, restart, and exit scenarios without crashes or memory issues.
