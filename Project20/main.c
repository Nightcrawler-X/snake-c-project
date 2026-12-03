#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <conio.h>     // _kbhit() и _getch() для считывания клавиш без Enter
#include <windows.h>   // SetConsoleCursorPosition(), GetTickCount64(), Sleep()
#include <time.h>      // time() для генератора случайных чисел

// Перечисление (enum) всех возможных состояний игры
typedef enum {
    MENU,       // Стартовое меню выбора скорости
    PLAYING,    // Идёт активная игра
    PAUSED,     // Игра на паузе
    GAME_OVER,  // Проигрыш (врезались в стену или в себя)
    WIN         // Победа (вся карта заполнена змейкой)
} State;

// Перечисление (enum) направлений движения змейки
typedef enum {
    NONE,       // Змейка ещё стоит на старте и ждёт первого нажатия
    UP,
    DOWN,
    LEFT,
    RIGHT
} Dir;

// Структура одной клетки на игровом поле
typedef struct {
    int x, y;
} Pos;

// Структура змейки
typedef struct {
    Pos *body;   // Динамический массив сегментов в куче (body[0] — голова)
    int len;     // Текущая длина змейки (сколько сегментов занято)
    int cap;     // Вместимость массива body (сколько всего памяти выделено)
    Dir dir;     // Текущее направление движения
    int turned;  // Флаг: 1 — уже повернули на этом шаге (защита от двойного нажатия)
} Snake;

// Главная структура состояния всей игры (передаётся в функции по указателю)
typedef struct {
    int w, h;        // Ширина и высота игрового поля
    Snake snake;     // Сама змейка
    Pos food;        // Координаты текущей еды (вложенная структура Pos)
    State state;     // Текущее состояние игры (меню, игра, пауза и т.д.)
    int score;       // Текущие очки
    int best;        // Рекорд за всё время
    int delay;       // Текущая задержка между шагами в миллисекундах (меньше = быстрее)
    int start_delay; // Выбранная в меню стартовая задержка (нужна для рестарта)
    int eaten;       // Сколько яблок съедено в текущей партии (для ускорения)
} Game;

// Загружает рекорд из файла best.txt.
// Если файла нет или в нём мусор/отрицательное число — безопасно возвращает 0.
int load_best(void) {
    FILE *f = fopen("best.txt", "r");
    int b = 0;
    if (!f) return 0;
    if (fscanf(f, "%d", &b) != 1 || b < 0) b = 0;
    fclose(f);
    return b;
}

// Сохраняет новый рекорд в файл best.txt.
void save_best(int best) {
    FILE *f = fopen("best.txt", "w");
    if (!f) return;
    fprintf(f, "%d\n", best);
    fclose(f);
}

// Переводит курсор консоли в левый верхний угол (0, 0),
// чтобы перерисовывать кадр поверх старого без мерцания.
void reset_cursor(void) {
    COORD p = { 0, 0 };
    SetConsoleCursorPosition(GetStdHandle(STD_OUTPUT_HANDLE), p);
}

// Проверяет, находится ли клетка (x, y) на змейке.
// Если skip_tail == 1, последний сегмент хвоста не проверяется (он уедет на этом шаге).
int on_snake(const Snake *s, int x, int y, int skip_tail) {
    int n = s->len;
    if (skip_tail && n > 1) n--;
    for (int i = 0; i < n; i++) {
        if (s->body[i].x == x && s->body[i].y == y) return 1;
    }
    return 0;
}

// Создаёт змейку: выделяет память через malloc на 4 сегмента и ставит голову в (x, y).
// Возвращает 1 при успехе или 0, если память не выделилась (malloc вернул NULL).
int init_snake(Snake *s, int x, int y) {
    s->cap = 4;
    s->len = 1;
    s->dir = NONE;
    s->turned = 0;
    s->body = malloc((size_t)s->cap * sizeof(Pos));
    if (!s->body) return 0; // Проверка на NULL по регламенту
    s->body[0].x = x;
    s->body[0].y = y;
    return 1;
}

// Освобождает динамическую память змейки (вызывается при рестарте и при выходе).
void free_snake(Snake *s) {
    free(s->body);
    s->body = NULL;
    s->len = 0;
    s->cap = 0;
}

// Увеличивает вместимость массива сегментов в 2 раза через realloc, если место кончилось.
int grow_snake(Snake *s) {
    if (s->len < s->cap) return 1; // Место ещё есть, расширять не нужно
    int new_cap = s->cap * 2;
    Pos *tmp = realloc(s->body, (size_t)new_cap * sizeof(Pos));
    if (!tmp) return 0; // Если realloc не удался, старый указатель s->body не теряется
    s->body = tmp;
    s->cap = new_cap;
    return 1;
}

// Ставит новую еду в случайную свободную клетку (никогда не ставит на змейку).
// Если свободных клеток не осталось (вся карта заполнена) — возвращает 0 (победа).
int spawn_food(Game *g) {
    int total = g->w * g->h;
    if (g->snake.len >= total) return 0; // Поле заполнено — победа

    int free_cells = total - g->snake.len;
    int pick = rand() % free_cells; // Выбираем номер случайной свободной клетки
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

// Запускает или полностью перезапускает игру с выбранной стартовой скоростью.
// Очищает старую память змейки и выделяет заново без утечек.
int start_game(Game *g, int speed_delay) {
    free_snake(&g->snake);
    if (!init_snake(&g->snake, g->w / 2, g->h / 2)) return 0;

    g->start_delay = speed_delay;
    g->delay = speed_delay;
    g->score = 0;
    g->eaten = 0;
    g->state = spawn_food(g) ? PLAYING : WIN;
    system("cls");
    return 1;
}

// Проверяет, являются ли два направления противоположными (разворот на 180 градусов).
int opposite(Dir a, Dir b) {
    return (a == UP && b == DOWN) || (a == DOWN && b == UP) ||
           (a == LEFT && b == RIGHT) || (a == RIGHT && b == LEFT);
}

// Меняет направление змейки, запрещая:
// 1) прямой разворот на 180 градусов;
// 2) повторный поворот на том же шаге (защита от быстрого двойного нажатия).
void set_dir(Snake *s, Dir d) {
    if (d == NONE || s->turned) return;
    if (s->dir != NONE && opposite(s->dir, d)) return;
    s->dir = d;
    s->turned = 1;
}

// Считывает нажатия клавиш без ожидания Enter и управляет состояниями игры.
void input(Game *g, int *run) {
    while (_kbhit()) {
        int ch = _getch();

        // Стрелки в Windows передают два кода: сначала 0 или 224, потом код стрелки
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

        // Выход из программы на X в любом состоянии
        if (ch == 'x' || ch == 'X') { *run = 0; return; }

        if (g->state == MENU) {
            if (ch == '1') start_game(g, 150); // Медленный старт (150 мс на шаг)
            if (ch == '2') start_game(g, 90);  // Быстрый старт (90 мс на шаг)
        } else if (g->state == PLAYING) {
            if (ch == 'w' || ch == 'W') set_dir(&g->snake, UP);
            if (ch == 's' || ch == 'S') set_dir(&g->snake, DOWN);
            if (ch == 'a' || ch == 'A') set_dir(&g->snake, LEFT);
            if (ch == 'd' || ch == 'D') set_dir(&g->snake, RIGHT);
            if (ch == 'p' || ch == 'P') { g->state = PAUSED; system("cls"); }
        } else if (g->state == PAUSED) {
            if (ch == 'p' || ch == 'P') { g->state = PLAYING; system("cls"); }
        } else if (g->state == GAME_OVER || g->state == WIN) {
            if (ch == 'r' || ch == 'R') start_game(g, g->start_delay); // Полный рестарт
            if (ch == 'm' || ch == 'M') { g->state = MENU; system("cls"); } // В меню
        }
    }
}

// Выполняет один шаг игры: движение головы, проверку столкновений, рост и ускорение.
void update(Game *g) {
    if (g->state != PLAYING) return;

    // Разрешаем новый поворот на этом шаге и ждём, пока игрок выберет направление
    g->snake.turned = 0;
    if (g->snake.dir == NONE) return;

    // Вычисляем следующую координату головы
    int nx = g->snake.body[0].x + (g->snake.dir == RIGHT) - (g->snake.dir == LEFT);
    int ny = g->snake.body[0].y + (g->snake.dir == DOWN)  - (g->snake.dir == UP);

    // 1. Проверка столкновения со стеной
    if (nx < 0 || nx >= g->w || ny < 0 || ny >= g->h) {
        g->state = GAME_OVER;
        system("cls");
        return;
    }

    // Проверяем, съест ли змейка еду на этом шаге
    int ate = (nx == g->food.x && ny == g->food.y);

    // 2. Проверка столкновения с телом.
    // Если еду НЕ съели (!ate == 1), кончик хвоста сейчас уедет, поэтому в него заезжать можно.
    if (on_snake(&g->snake, nx, ny, !ate)) {
        g->state = GAME_OVER;
        system("cls");
        return;
    }

    // Запоминаем старый хвост на случай роста, увеличиваем массив при необходимости
    Pos old_tail = g->snake.body[g->snake.len - 1];
    if (ate) {
        if (!grow_snake(&g->snake)) {
            g->state = GAME_OVER;
            system("cls");
            return;
        }
        g->snake.len++;
    }

    // Сдвигаем сегменты тела с конца к голове, сохраняя порядок
    for (int i = g->snake.len - 1; i > 0; i--) {
        g->snake.body[i] = (ate && i == g->snake.len - 1) ? old_tail : g->snake.body[i - 1];
    }
    // Ставим голову на новую клетку
    g->snake.body[0].x = nx;
    g->snake.body[0].y = ny;

    // Если съели еду: начисляем очки, обновляем рекорд, ускоряемся и спавним новую еду
    if (ate) {
        g->score += 10;
        g->eaten++;
        if (g->score > g->best) {
            g->best = g->score;
            save_best(g->best);
        }
        // Каждые 3 яблока уменьшаем задержку на 15 мс, но не быстрее 45 мс
        if (g->eaten % 3 == 0 && g->delay > 45) {
            g->delay -= 15;
            if (g->delay < 45) g->delay = 45;
        }
        // Если спавнить еду больше некуда — игрок заполнил всё поле и победил
        if (!spawn_food(g)) {
            g->state = WIN;
            system("cls");
        }
    }
}

// Отрисовывает текущий экран: меню, игровое поле, паузу или экран победы/проигрыша.
void draw(const Game *g) {
    reset_cursor();

    if (g->state == MENU) {
        printf("=== SNAKE ===\nBest: %d\n\n1 - Slow start\n2 - Fast start\n\nWASD / Arrows | P - Pause | X - Exit\n", g->best);
        return;
    }

    // Рисуем рамку (#), голову (O), еду (*) и тело (o)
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

// Главная функция программы: инициализирует игру, крутит главный цикл и чистит память.
int main(void) {
    srand((unsigned)time(NULL));

    Game g = { .w = 20, .h = 15, .best = load_best(), .state = MENU };
    if (!init_snake(&g.snake, g.w / 2, g.h / 2)) return 1;

    int run = 1;
    ULONGLONG last = GetTickCount64(); // Время последнего шага змейки

    while (run) {
        input(&g, &run);

        // Двигаем змейку только в состоянии PLAYING и только когда прошёл интервал g.delay
        if (g.state == PLAYING && GetTickCount64() - last >= (ULONGLONG)g.delay) {
            update(&g);
            last = GetTickCount64();
        }

        draw(&g);
        Sleep(15); // Небольшая пауза, чтобы не грузить процессор на 100%
    }

    // Освобождаем динамическую память перед выходом из программы
    free_snake(&g.snake);
    return 0;
}
