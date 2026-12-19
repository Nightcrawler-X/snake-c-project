#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <conio.h>   // _kbhit() and _getch() for clearing the console input buffer
#include <windows.h> // GetAsyncKeyState(), SetConsoleCursorPosition(), GetTickCount64(), Sleep()
#include <time.h>    // time() for seeding the random number generator
#include <string.h>  // strcmp() for the --test command-line flag

// Speed-up tuning: every SPEEDUP_EVERY eaten items the delay is multiplied by SPEEDUP_PERCENT / 100
#define MIN_DELAY 70       // Lowest allowed step delay in milliseconds
#define SPEEDUP_EVERY 5    // Number of food items between speed-ups
#define SPEEDUP_PERCENT 94 // New delay = old delay * 94% (about 6% faster each time)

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
    Pos* body;  // Dynamic array of segments on the heap (body[0] is the head)
    int len;    // Current length of the snake (number of occupied segments)
    int cap;    // Capacity of the body array (total allocated memory)
    Dir dir;    // Current movement direction
    int turned; // Flag: 1 if already turned during this tick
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
    int eaten;          // Number of food items eaten in the current run
    ULONGLONG last_tick;// Timestamp of the last snake step
    int need_redraw;    // Flag: 1 if the screen needs to be redrawn
    int p_down;         // Previous state of the P key (for reliable press detection)
    int r_down;         // Previous state of the R key (for reliable press detection)
    int m_down;         // Previous state of the M key (for reliable press detection)
    int key_down[4];    // Previous state of UP/DOWN/LEFT/RIGHT keys (for press detection)
    int test;           // 1 if started with --test (small board, high score is not saved)
} Game;

int load_best(void);
void save_best(int best);
void hide_cursor(void);
void reset_cursor(void);
int on_snake(const Snake* s, int x, int y, int skip_tail);
int snake_create(Snake* s, int x, int y);
void snake_destroy(Snake* s);
int grow_snake(Snake* s);
Game* game_create(int w, int h, int test);
void game_destroy(Game* g);
int spawn_food(Game* g);
int start_game(Game* g, int speed_delay);
int opposite(Dir a, Dir b);
void set_dir(Snake* s, Dir d);
void input(Game* g, int* run);
void update(Game* g, int* run);
void draw(const Game* g);

// Entry point: creates the game on the heap, runs the main loop, and destroys it on exit.
// Run with "--test" to get a tiny 4x3 board (same game logic) for demonstrating rare cases.
int main(int argc, char** argv) {
    int test = (argc > 1 && strcmp(argv[1], "--test") == 0);

    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    srand((unsigned)time(NULL));
    hide_cursor();

    Game* g = test ? game_create(4, 3, 1) : game_create(20, 15, 0);
    if (!g) return 1;

    int run = 1;

    while (run) {
        input(g, &run);

        // Advance snake at the same interval in every direction
        if (g->state == PLAYING && GetTickCount64() - g->last_tick >= (ULONGLONG)g->delay) {
            update(g, &run);
            g->last_tick = GetTickCount64();
        }

        // Redraw screen only when state or positions have changed
        if (g->need_redraw) {
            draw(g);
            g->need_redraw = 0;
        }

        Sleep(15); // Brief sleep to prevent 100% CPU usage
    }

    // Free all dynamic memory (snake body and the game state itself) before exiting
    game_destroy(g);
    return 0;
}

// Loads the high score from best.txt (safely returns 0 if missing or invalid)
int load_best(void) {
    FILE* f = fopen("best.txt", "r");
    int b = 0;
    if (!f) return 0;
    if (fscanf(f, "%d", &b) != 1 || b < 0) b = 0;
    fclose(f);
    return b;
}

// Saves a new high score to best.txt
void save_best(int best) {
    FILE* f = fopen("best.txt", "w");
    if (!f) return;
    fprintf(f, "%d\n", best);
    fclose(f);
}

// Hides the blinking console cursor to prevent visual artifacts during redraws
void hide_cursor(void) {
    CONSOLE_CURSOR_INFO ci = { 100, FALSE };
    SetConsoleCursorInfo(GetStdHandle(STD_OUTPUT_HANDLE), &ci);
}

// Moves the console cursor to the top-left corner (0, 0) to overwrite the frame cleanly
void reset_cursor(void) {
    COORD p = { 0, 0 };
    SetConsoleCursorPosition(GetStdHandle(STD_OUTPUT_HANDLE), p);
}

// Checks if cell (x, y) is occupied by the snake
int on_snake(const Snake* s, int x, int y, int skip_tail) {
    int n = s->len;
    if (skip_tail && n > 1) n--;
    for (int i = 0; i < n; i++) {
        if (s->body[i].x == x && s->body[i].y == y) return 1;
    }
    return 0;
}

// Creates the snake: allocates memory for 4 segments via malloc and places the head at (x, y)
int snake_create(Snake* s, int x, int y) {
    s->cap = 4;
    s->len = 1;
    s->dir = NONE;
    s->turned = 0;
    s->body = (Pos*)malloc((size_t)s->cap * sizeof(Pos));
    if (!s->body) return 0;
    s->body[0].x = x;
    s->body[0].y = y;
    return 1;
}

// Destroys the snake: frees its dynamic memory (safe to call twice)
void snake_destroy(Snake* s) {
    free(s->body);
    s->body = NULL;
    s->len = 0;
    s->cap = 0;
}

// Doubles the capacity of the segment array via realloc when full
int grow_snake(Snake* s) {
    if (s->len < s->cap) return 1;
    int new_cap = s->cap * 2;
    Pos* tmp = (Pos*)realloc(s->body, (size_t)new_cap * sizeof(Pos));
    if (!tmp) return 0;
    s->body = tmp;
    s->cap = new_cap;
    return 1;
}

// Allocates the whole game state on the heap (calloc), loads the high score and creates the snake.
// Returns NULL if any allocation fails (nothing is leaked in that case).
Game* game_create(int w, int h, int test) {
    Game* g = (Game*)calloc(1, sizeof(Game));
    if (!g) return NULL;
    g->w = w;
    g->h = h;
    g->test = test;
    g->best = load_best();
    g->state = MENU;
    g->need_redraw = 1;
    g->delay = 150;
    g->start_delay = 150;
    if (!snake_create(&g->snake, w / 2, h / 2)) {
        free(g);
        return NULL;
    }
    g->last_tick = GetTickCount64();
    return g;
}

// Frees the snake body and then the game state itself
void game_destroy(Game* g) {
    if (!g) return;
    snake_destroy(&g->snake);
    free(g);
}

// Spawns new food on a random empty cell (returns 0 if board is full)
int spawn_food(Game* g) {
    int total = g->w * g->h;
    if (g->snake.len >= total) return 0;
    int free_cells = total - g->snake.len;
    int pick = rand() % free_cells;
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

// Starts or restarts the game with the chosen initial speed and resets the step timer
int start_game(Game* g, int speed_delay) {
    snake_destroy(&g->snake);
    if (!snake_create(&g->snake, g->w / 2, g->h / 2)) return 0;
    g->start_delay = speed_delay;
    g->delay = speed_delay;
    g->score = 0;
    g->eaten = 0;

    // Reset key edge-detection state so the first press after a restart is not ignored
    for (int i = 0; i < 4; i++) g->key_down[i] = 0;

    g->state = spawn_food(g) ? PLAYING : WIN;
    g->last_tick = GetTickCount64();
    g->need_redraw = 1;
    system("cls");
    return 1;
}

// Checks if two directions are opposite (180-degree reversal)
int opposite(Dir a, Dir b) {
    return (a == UP && b == DOWN) || (a == DOWN && b == UP) ||
        (a == LEFT && b == RIGHT) || (a == RIGHT && b == LEFT);
}

// Changes the snake's direction while preventing 180-degree turns and double-taps per tick
void set_dir(Snake* s, Dir d) {
    // Ignore "same direction" so a held key cannot use up the one allowed turn per tick
    if (d == NONE || d == s->dir || s->turned) return;
    if (s->dir != NONE && opposite(s->dir, d)) return;
    s->dir = d;
    s->turned = 1;
}

// Reads physical key states via WinAPI (works regardless of keyboard layout or Caps Lock)
void input(Game* g, int* run) {
    // Exit on X or Esc
    if (GetAsyncKeyState('X') & 0x8000 || GetAsyncKeyState(VK_ESCAPE) & 0x8000) {
        *run = 0;
        return;
    }

    // Detect a fresh press of P: key is down now but was not down on the previous poll
    int p_now = (GetAsyncKeyState('P') & 0x8000) != 0;
    int p_pressed = p_now && !g->p_down;
    g->p_down = p_now;

    // Detect a fresh press of R: restart works in any state except the menu
    int r_now = (GetAsyncKeyState('R') & 0x8000) != 0;
    int r_pressed = r_now && !g->r_down;
    g->r_down = r_now;

    // Detect a fresh press of M: opens the menu from pause, game over or win
    int m_now = (GetAsyncKeyState('M') & 0x8000) != 0;
    int m_pressed = m_now && !g->m_down;
    g->m_down = m_now;

    if (r_pressed && g->state != MENU) {
        if (!start_game(g, g->start_delay)) {
            *run = 0;
            return;
        }
        while (_kbhit()) (void)_getch();
        return;
    }

    if (g->state == MENU) {
        if ((GetAsyncKeyState('1') & 0x8000 || GetAsyncKeyState(VK_NUMPAD1) & 0x8000) && !start_game(g, 150)) {
            *run = 0;
            return;
        }
        if ((GetAsyncKeyState('2') & 0x8000 || GetAsyncKeyState(VK_NUMPAD2) & 0x8000) && !start_game(g, 90)) {
            *run = 0;
            return;
        }
    }
    else if (g->state == PLAYING) {
        // Turn only on a fresh key press, so a still-held old key cannot turn the snake back
        int now[4] = {
            (GetAsyncKeyState('W') & 0x8000) || (GetAsyncKeyState(VK_UP) & 0x8000),
            (GetAsyncKeyState('S') & 0x8000) || (GetAsyncKeyState(VK_DOWN) & 0x8000),
            (GetAsyncKeyState('A') & 0x8000) || (GetAsyncKeyState(VK_LEFT) & 0x8000),
            (GetAsyncKeyState('D') & 0x8000) || (GetAsyncKeyState(VK_RIGHT) & 0x8000)
        };
        Dir dirs[4] = { UP, DOWN, LEFT, RIGHT };
        for (int i = 0; i < 4; i++) {
            if (now[i] && !g->key_down[i]) set_dir(&g->snake, dirs[i]);
            g->key_down[i] = now[i];
        }

        // Pause on a fresh press of P (compare with the previous state instead of the unreliable 0x0001 bit)
        if (p_pressed) {
            g->state = PAUSED;
            g->need_redraw = 1;
            system("cls");
        }
    }
    else if (g->state == PAUSED) {
        if (p_pressed) {
            g->state = PLAYING;
            g->last_tick = GetTickCount64();
            g->need_redraw = 1;
            system("cls");
        }
        else if (m_pressed) {
            // Open the menu from pause (the current run is discarded when a new game is started)
            g->state = MENU;
            g->need_redraw = 1;
            system("cls");
        }
    }
    else if (g->state == GAME_OVER || g->state == WIN) {
        if (m_pressed) {
            g->state = MENU;
            g->need_redraw = 1;
            system("cls");
        }
    }

    // Flush console input buffer so pressed keys do not leak into the terminal after exit
    while (_kbhit()) (void)_getch();
}

// Advances the game by one tick: moves the head, checks collisions, handles growth and speed-up
void update(Game* g, int* run) {
    if (g->state != PLAYING) return;

    g->snake.turned = 0;
    if (g->snake.dir == NONE) return;

    int nx = g->snake.body[0].x + (g->snake.dir == RIGHT) - (g->snake.dir == LEFT);
    int ny = g->snake.body[0].y + (g->snake.dir == DOWN) - (g->snake.dir == UP);

    // 1. Check wall collision
    if (nx < 0 || nx >= g->w || ny < 0 || ny >= g->h) {
        g->state = GAME_OVER;
        g->need_redraw = 1;
        system("cls");
        return;
    }

    int ate = (nx == g->food.x && ny == g->food.y);

    // 2. Check self-collision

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

    // Handle food consumption: add score, update high score, speed up, and spawn new food
    if (ate) {
        g->score += 10;
        g->eaten++;
        if (g->score > g->best) {
            g->best = g->score;
            if (!g->test) save_best(g->best); // test mode must not overwrite the real record
        }

        // Proportional speed-up: every SPEEDUP_EVERY items the delay shrinks by ~6%,
        // never going below MIN_DELAY
        if (g->eaten % SPEEDUP_EVERY == 0 && g->delay > MIN_DELAY) {
            int d = g->delay * SPEEDUP_PERCENT / 100;
            if (d >= g->delay) d = g->delay - 1; // guard against integer rounding stalling the speed-up
            if (d < MIN_DELAY) d = MIN_DELAY;
            g->delay = d;
        }

        if (!spawn_food(g)) {
            g->state = WIN;
            system("cls");
        }
    }
    g->need_redraw = 1;
}

// Renders the current screen: menu, board, pause overlay, or game over/win message
void draw(const Game* g) {
    reset_cursor();

    if (g->state == MENU) {
        printf("=== SNAKE ===%s\nBest: %d\n\n1 - Slow start\n2 - Fast start\n\nWASD / Arrows | P - Pause | R - Restart | X - Exit\n",
            g->test ? " [TEST MODE: 4x3 board]" : "", g->best);
        return;
    }

    // Draw each logical cell twice horizontally to make the visual cells closer to square
    for (int y = -1; y <= g->h; y++) {
        for (int x = -1; x <= g->w; x++) {
            if (y == -1 || y == g->h || x == -1 || x == g->w) printf("▪▪");
            else if (x == g->snake.body[0].x && y == g->snake.body[0].y) printf("██");
            else if (x == g->food.x && y == g->food.y) printf("◆◆");
            else if (on_snake(&g->snake, x, y, 0)) printf("▓▓");
            else printf("  ");
        }
        putchar('\n');
    }

    printf("Score: %d | Best: %d | Delay: %d ms | P - Pause | R - Restart\n", g->score, g->best, g->delay);
    if (g->state == PAUSED) printf("PAUSED (P to resume | M - Menu)\n");
    if (g->state == GAME_OVER) printf("GAME OVER! R - Restart | M - Menu | X - Exit\n");
    if (g->state == WIN) printf("YOU WIN! R - Restart | M - Menu | X - Exit\n");
}
