#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <conio.h>   // _kbhit() and _getch() for reading keystrokes without Enter
#include <windows.h> // SetConsoleCursorPosition(), GetTickCount64(), Sleep()
#include <time.h>    // time() for seeding the random number generator

// Enumeration of all possible game states
typedef enum {
    MENU,      // Start menu for speed selection
    PLAYING,   // Active gameplay
    PAUSED,    // Game is paused
    GAME_OVER, // Loss (collided with a wall or self)
    WIN        // Victory (entire map is filled by the snake)
} State;

// Enumeration of snake movement directions
typedef enum {
    NONE,      // Snake is stationary at the start, waiting for first input
    UP, DOWN, LEFT, RIGHT
} Dir;

// Structure representing a single grid cell on the board
typedef struct {
    int x, y;
} Pos;

// Structure representing the snake
typedef struct {
    Pos *body;  // Dynamic array of segments on the heap (body[0] is the head)
    int len;    // Current length of the snake (number of occupied segments)
    int cap;    // Capacity of the body array (total allocated memory)
    Dir dir;    // Current movement direction
    int turned; // Flag: 1 if already turned during this tick (prevents double-tap self-collision)
} Snake;

// Main game state structure (passed to functions by pointer)
typedef struct {
    int w, h;           // Width and height of the playing field
    Snake snake;        // The snake instance
    Pos food;           // Coordinates of the current food item
    State state;        // Current game state (menu, playing, paused, etc.)
    int score;          // Current score
    int best;           // All-time high score
    int delay;          // Current step delay in milliseconds (lower = faster)
    int start_delay;    // Initial delay selected in the menu (used for restarts)
    int eaten;          // Number of apples eaten in the current run (used for speed scaling)
    ULONGLONG last_tick;// Timestamp of the last snake step
    int need_redraw;    // Flag: 1 if the screen needs to be redrawn
} Game;

// Loads the high score from best.txt.
// Safely returns 0 if the file is missing or contains invalid/negative data.
int load_best(void) {
    FILE *f = fopen("best.txt", "r");
    int b = 0;
    if (!f) return 0;
    if (fscanf(f, "%d", &b) != 1 || b < 0) b = 0;
    fclose(f);
    return b;
}

// Saves a new high score to best.txt.
void save_best(int best) {
    FILE *f = fopen("best.txt", "w");
    if (!f) return;
    fprintf(f, "%d\n", best);
    fclose(f);
}

// Hides the blinking console cursor to prevent visual artifacts during redraws.
void hide_cursor(void) {
    CONSOLE_CURSOR_INFO ci = { 100, FALSE };
    SetConsoleCursorInfo(GetStdHandle(STD_OUTPUT_HANDLE), &ci);
}

// Moves the console cursor to the top-left corner (0, 0)
// to overwrite the previous frame cleanly without flickering.
void reset_cursor(void) {
    COORD p = { 0, 0 };
    SetConsoleCursorPosition(GetStdHandle(STD_OUTPUT_HANDLE), p);
}

// Checks if cell (x, y) is occupied by the snake.
// If skip_tail == 1, the last tail segment is ignored (since it will move away on this tick).
int on_snake(const Snake *s, int x, int y, int skip_tail) {
    int n = s->len;
    if (skip_tail && n > 1) n--;
    for (int i = 0; i < n; i++) {
        if (s->body[i].x == x && s->body[i].y == y) return 1;
    }
    return 0;
}

// Initializes the snake: allocates memory for 4 segments via malloc and places the head at (x, y).
// Returns 1 on success, or 0 if memory allocation fails.
int init_snake(Snake *s, int x, int y) {
    s->cap = 4;
    s->len = 1;
    s->dir = NONE;
    s->turned = 0;
    s->body = malloc((size_t)s->cap * sizeof(Pos));
    if (!s->body) return 0;
    s->body[0].x = x;
    s->body[0].y = y;
    return 1;
}

// Frees the snake's dynamic memory (called on restart and exit).
void free_snake(Snake *s) {
    free(s->body);
    s->body = NULL;
    s->len = 0;
    s->cap = 0;
}

// Doubles the capacity of the segment array via realloc when full.
int grow_snake(Snake *s) {
    if (s->len < s->cap) return 1; // Enough capacity remaining
    int new_cap = s->cap * 2;
    Pos *tmp = realloc(s->body, (size_t)new_cap * sizeof(Pos));
    if (!tmp) return 0; // Keep old pointer intact if realloc fails
    s->body = tmp;
    s->cap = new_cap;
    return 1;
}

// Spawns new food on a random empty cell (never on the snake).
// Returns 0 if no free cells remain (entire board is filled -> win).
int spawn_food(Game *g) {
    int total = g->w * g->h;
    if (g->snake.len >= total) return 0; // Board is full — victory
    int free_cells = total - g->snake.len;
    int pick = rand() % free_cells; // Pick a random free cell index
    int k = 0;
    for (int y = 0; y < g->h; y++) {
        for (int x = 0; x < g->w; x++) {
            if (!on_snake(&g->snake, x, y, 0)) {
                if (k == pick) {
                    g->food.x = x;
                    g->food.y = y;
                    return 1;
                }
                k++;
            }
        }
    }
    return 0;
}

// Starts or restarts the game with the chosen initial speed and resets the step timer.
// Frees previous snake memory and reallocates cleanly without leaks.
int start_game(Game *g, int speed_delay) {
    free_snake(&g->snake);
    if (!init_snake(&g->snake, g->w / 2, g->h / 2)) return 0;
    g->start_delay = speed_delay;
    g->delay = speed_delay;
    g->score = 0;
    g->eaten = 0;
    g->state = spawn_food(g) ? PLAYING : WIN;
    g->last_tick = GetTickCount64(); // Reset timer on game start
    g->need_redraw = 1;
    system("cls");
    return 1;
}

// Checks if two directions are opposite (180-degree reversal).
int opposite(Dir a, Dir b) {
    return (a == UP && b == DOWN) || (a == DOWN && b == UP) ||
           (a == LEFT && b == RIGHT) || (a == RIGHT && b == LEFT);
}

// Changes the snake's direction while preventing:
// 1) direct 180-degree turns;
// 2) multiple turns within the same game tick.
void set_dir(Snake *s, Dir d) {
    if (d == NONE || s->turned) return;
    if (s->dir != NONE && opposite(s->dir, d)) return;
    s->dir = d;
    s->turned = 1;
}

// Reads keyboard input non-blockingly and handles game state transitions.
void input(Game *g, int *run) {
    while (_kbhit()) {
        int ch = _getch();
        // Arrow keys on Windows send two codes: 0 or 224 first, followed by the scan code
        if (ch == 0 || ch == 224) {
            int arrow = _getch();
            if (g->state == PLAYING) {
                if (arrow == 72) set_dir(&g->snake, UP);
                if (arrow == 80) set_dir(&g->snake, DOWN);
                if (arrow == 75) set_dir(&g->snake, LEFT);
                if (arrow == 77) set_dir(&g->snake, RIGHT);
            }
            continue;
        }
        // Exit the application on 'X' from any state
        if (ch == 'x' || ch == 'X') {
            *run = 0;
            return;
        }
        if (g->state == MENU) {
            if (ch == '1' && !start_game(g, 150)) { *run = 0; return; } // Slow start (150 ms)
            if (ch == '2' && !start_game(g, 90))  { *run = 0; return; } // Fast start (90 ms)
        } else if (g->state == PLAYING) {
            if (ch == 'w' || ch == 'W') set_dir(&g->snake, UP);
            if (ch == 's' || ch == 'S') set_dir(&g->snake, DOWN);
            if (ch == 'a' || ch == 'A') set_dir(&g->snake, LEFT);
            if (ch == 'd' || ch == 'D') set_dir(&g->snake, RIGHT);
            if (ch == 'p' || ch == 'P') {
                g->state = PAUSED;
                g->need_redraw = 1;
                system("cls");
            }
        } else if (g->state == PAUSED) {
            if (ch == 'p' || ch == 'P') {
                g->state = PLAYING;
                g->last_tick = GetTickCount64(); // Reset timer upon resuming
                g->need_redraw = 1;
                system("cls");
            }
        } else if (g->state == GAME_OVER || g->state == WIN) {
            if ((ch == 'r' || ch == 'R') && !start_game(g, g->start_delay)) {
                *run = 0;
                return;
            }
            if (ch == 'm' || ch == 'M') {
                g->state = MENU;
                g->need_redraw = 1;
                system("cls");
            }
        }
    }
}

// Advances the game by one tick: moves the head, checks collisions, handles growth and speed-up.
void update(Game *g, int *run) {
    if (g->state != PLAYING) return;

    // Allow a new turn on this tick and wait until the player picks a direction
    g->snake.turned = 0;
    if (g->snake.dir == NONE) return;

    // Calculate next head coordinates
    int nx = g->snake.body[0].x + (g->snake.dir == RIGHT) - (g->snake.dir == LEFT);
    int ny = g->snake.body[0].y + (g->snake.dir == DOWN) - (g->snake.dir == UP);

    // 1. Check wall collision
    if (nx < 0 || nx >= g->w || ny < 0 || ny >= g->h) {
        g->state = GAME_OVER;
        g->need_redraw = 1;
        system("cls");
        return;
    }

    // Check if the snake eats food on this step
    int ate = (nx == g->food.x && ny == g->food.y);

    // 2. Check self-collision.
    // If food was NOT eaten (!ate == 1), the tail tip will move away, so entering it is safe.
    if (on_snake(&g->snake, nx, ny, !ate)) {
        g->state = GAME_OVER;
        g->need_redraw = 1;
        system("cls");
        return;
    }

    // Save old tail position for growth; exit safely if realloc fails
    Pos old_tail = g->snake.body[g->snake.len - 1];
    if (ate && !grow_snake(&g->snake)) {
        *run = 0;
        return;
    }
    if (ate) g->snake.len++;

    // Shift body segments from tail to head
    for (int i = g->snake.len - 1; i > 0; i--) {
        g->snake.body[i] = (ate && i == g->snake.len - 1) ? old_tail : g->snake.body[i - 1];
    }

    // Place head at the new position
    g->snake.body[0].x = nx;
    g->snake.body[0].y = ny;

