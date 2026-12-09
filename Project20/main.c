#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <conio.h>   // _kbhit() and _getch() for reading keystrokes without Enter
#include <windows.h> // SetConsoleCursorPosition(), GetTickCount64(), Sleep()
#include <time.h>    // time() for seeding the random number generator

typedef enum {
    MENU,      // Start menu for speed selection
    PLAYING,   // Active gameplay
    PAUSED,    // Game is paused
    GAME_OVER, // Loss (collided with a wall or self)
    WIN        // Victory (entire map is filled by the snake)
} State;

typedef enum {
    NONE,      // Snake is stationary at the start, waiting for first input
    UP, DOWN, LEFT, RIGHT
} Dir;

typedef struct {
    int x, y;
} Pos;

typedef struct {
    Pos *body;  // Dynamic array of segments on the heap (body[0] is the head)
    int len;    // Current length of the snake
    int cap;    // Capacity of the body array
    Dir dir;    // Current movement direction
    int turned; // Flag: 1 if already turned during this tick
} Snake;

typedef struct {
    int w, h;           // Width and height of the playing field
    Snake snake;        // The snake instance
    Pos food;           // Coordinates of the current food item
    State state;        // Current game state
    int score;          // Current score
    int best;           // All-time high score
    int delay;          // Current step delay in milliseconds
    int start_delay;    // Initial delay selected in the menu
    int eaten;          // Number of apples eaten in the current run
    ULONGLONG last_tick;// Timestamp of the last snake step
    int need_redraw;    // Flag: 1 if the screen needs to be redrawn
} Game;

int load_best(void) {
    FILE *f = fopen("best.txt", "r");
    int b = 0;
    if (!f) return 0;
    if (fscanf(f, "%d", &b) != 1 || b < 0) b = 0;
    fclose(f);
    return b;
}

void save_best(int best) {
    FILE *f = fopen("best.txt", "w");
    if (!f) return;
    fprintf(f, "%d\n", best);
    fclose(f);
}

void hide_cursor(void) {
    CONSOLE_CURSOR_INFO ci = { 100, FALSE };
    SetConsoleCursorInfo(GetStdHandle(STD_OUTPUT_HANDLE), &ci);
}

void reset_cursor(void) {
    COORD p = { 0, 0 };
    SetConsoleCursorPosition(GetStdHandle(STD_OUTPUT_HANDLE), p);
}

int on_snake(const Snake *s, int x, int y, int skip_tail) {
    int n = s->len;
    if (skip_tail && n > 1) n--;
    for (int i = 0; i < n; i++) {
        if (s->body[i].x == x && s->body[i].y == y) return 1;
    }
    return 0;
}

int init_snake(Snake *s, int x, int y) {
    s->cap = 4;
    s->len = 1;
    s->dir = NONE;
    s->turned = 0;
    s->body = (Pos *)malloc((size_t)s->cap * sizeof(Pos));
    if (!s->body) return 0;
    s->body[0].x = x;
    s->body[0].y = y;
    return 1;
}

void free_snake(Snake *s) {
    free(s->body);
    s->body = NULL;
    s->len = 0;
    s->cap = 0;
}

int grow_snake(Snake *s) {
    if (s->len < s->cap) return 1;
    int new_cap = s->cap * 2;
    Pos *tmp = (Pos *)realloc(s->body, (size_t)new_cap * sizeof(Pos));
    if (!tmp) return 0;
    s->body = tmp;
    s->cap = new_cap;
    return 1;
}

int spawn_food(Game *g) {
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

int start_game(Game *g, int speed_delay) {
    free_snake(&g->snake);
    if (!init_snake(&g->snake, g->w / 2, g->h / 2)) return 0;
    g->start_delay = speed_delay;
    g->delay = speed_delay;
    g->score = 0;
    g->eaten = 0;
    g->state = spawn_food(g) ? PLAYING : WIN;
    g->last_tick = GetTickCount64();
    g->need_redraw = 1;
    system("cls");
    return 1;
}

int opposite(Dir a, Dir b) {
    return (a == UP && b == DOWN) || (a == DOWN && b == UP) ||
           (a == LEFT && b == RIGHT) || (a == RIGHT && b == LEFT);
}

void set_dir(Snake *s, Dir d) {
    if (d == NONE || s->turned) return;
    if (s->dir != NONE && opposite(s->dir, d)) return;
    s->dir = d;
    s->turned = 1;
}

void input(Game *g, int *run) {
    while (_kbhit()) {
        int ch = _getch();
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
        if (ch == 'x' || ch == 'X') {
            *run = 0;
            return;
        }
        if (g->state == MENU) {
            if (ch == '1' && !start_game(g, 150)) { *run = 0; return; }
            if (ch == '2' && !start_game(g, 90))  { *run = 0; return; }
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
                g->last_tick = GetTickCount64();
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

void update(Game *g, int *run) {
    if (g->state != PLAYING) return;

    g->snake.turned = 0;
    if (g->snake.dir == NONE) return;

    int nx = g->snake.body[0].x + (g->snake.dir == RIGHT) - (g->snake.dir == LEFT);
    int ny = g->snake.body[0].y + (g->snake.dir == DOWN) - (g->snake.dir == UP);

    if (nx < 0 || nx >= g->w || ny < 0 || ny >= g->h) {
        g->state = GAME_OVER;
        g->need_redraw = 1;
        system("cls");
        return;
    }

    int ate = (nx == g->food.x && ny == g->food.y);

    if (on_snake(&g->snake, nx, ny, !ate)) {
        g->state = GAME_OVER;
        g->need_redraw = 1;
        system("cls");
        return;
    }

    Pos old_tail = g->snake.body[g->snake.len - 1];
    if (ate && !grow_snake(&g->snake)) {
        *run = 0;
        return;
    }
    if (ate) g->snake.len++;

    for (int i = g->snake.len - 1; i > 0; i--) {
        g->snake.body[i] = (ate && i == g->snake.len - 1) ? old_tail : g->snake.body[i - 1];
    }

    g->snake.body[0].x = nx;
    g->snake.body[0].y = ny;

    if (ate) {
        g->score += 10;
        g->eaten++;
        if (g->score > g->best) {
            g->best = g->score;
            save_best(g->best);
        }
        if (g->eaten % 3 == 0 && g->delay > 45) {
            g->delay -= 15;
            if (g->delay < 45) g->delay = 45;
        }
        if (!spawn_food(g)) {
            g->state = WIN;
            system("cls");
        }
    }

    g->need_redraw = 1;
}

void draw(const Game *g) {
    reset_cursor();
    if (g->state == MENU) {
        printf("=== SNAKE ===\nBest: %d\n\n1 - Slow start\n2 - Fast start\n\nWASD / Arrows | P - Pause | X - Exit\n", g->best);
        return;
    }

    for (int y = -1; y <= g->h; y++) {
        for (int x = -1; x <= g->w; x++) {
            if (y == -1 || y == g->h || x == -1 || x == g->w) putchar('#');
            else if (x == g->snake.body[0].x && y == g->snake.body[0].y) putchar('O');
            else if (x == g->food.x && y == g->food.y) putchar('*');
            else putchar(on_snake(&g->snake, x, y, 0) ? 'o' : ' ');
        }
        putchar('\n');
    }
    printf("Score: %d | Best: %d | Delay: %d ms\n", g->score, g->best, g->delay);
    if (g->state == PAUSED) printf("PAUSED (P to resume)\n");
    if (g->state == GAME_OVER) printf("GAME OVER! R - Restart | M - Menu | X - Exit\n");
    if (g->state == WIN) printf("YOU WIN! R - Restart | M - Menu | X - Exit\n");
}

int main(void) {
    srand((unsigned)time(NULL));
    hide_cursor();

    Game g = { .w = 20, .h = 15, .best = load_best(), .state = MENU, .need_redraw = 1 };
    if (!init_snake(&g.snake, g.w / 2, g.h / 2)) return 1;

    int run = 1;
    g.last_tick = GetTickCount64();

    while (run) {
        input(&g, &run);

        if (g.state == PLAYING && GetTickCount64() - g.last_tick >= (ULONGLONG)g.delay) {
            update(&g, &run);
            g.last_tick = GetTickCount64();
        }

        if (g.need_redraw) {
            draw(&g);
            g.need_redraw = 0;
        }

        Sleep(15);
    }

    free_snake(&g.snake);
    return 0;
}
