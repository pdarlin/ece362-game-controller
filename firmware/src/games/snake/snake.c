//include other files
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include "pico/stdlib.h"
#include "buttons.h"
#include "audio.h"
#include "haptic.h"
#include "display.h"
#include "game_files.h"
#include "snake.h"


//Files on the SD card (all optional: without a card Snake uses the defaults below)
//  0:/snake/game.cfg     start_speed_ms, speed_up_ms, min_speed_ms
//  0:/snake/level1.txt   32 x 24 characters: '#' = wall, 'S' = where the head starts, anything else = empty
//  0:/snake/hiscore.txt  best score, written whenever it's beaten
#define SNAKE_FOLDER    "0:/snake"
#define LEVEL_FILE      "level1.txt"


//Board: 32 x 24 squares of 10 px = the whole 320 x 240 screen.
//Row 0 is always wall and doubles as the score bar.
#define GRID_W          32
#define GRID_H          24
#define CELL_PX         10
#define MAX_LENGTH      (GRID_W * GRID_H)
#define START_LENGTH    3
#define START_X         8       // where the head starts
#define START_Y         12

//Speed (ms per square: smaller = faster). game.cfg can change the first three.
#define START_STEP_MS        150    // start_speed_ms
#define SPEED_UP_MS          5      // speed_up_ms: gets this much faster per food
#define MIN_STEP_MS          60     // min_speed_ms: fastest it can go
#define MAX_STEP_MS          300    // slowest it can go (gyro tilted all the way back)
#define TILT_SPEED_PERCENT   50     // full tilt changes the speed by this much
#define TILT_SPEED_SIGN      1      // flip to -1 if tilting forward slows it down
#define MAX_STEPS_PER_FRAME  2      // catch up at most this many squares after a slow frame

//Controls
#define BTN_GO               BUTTON_BIT(BTN_A)   // start / resume / play again
#define BTN_BACK             BUTTON_BIT(BTN_B)   // pause / back to the menu
#define STICK_TURN           64     // stick past this turns the snake
#define STICK_UP_SIGN        1      // flip to -1 if up on the stick turns the snake down
#define TURN_QUEUE_SIZE      2      // remembers 2 quick turns between moves

//Colors (RGB565)
#define COLOR_BG             COLOR_BLACK
#define COLOR_WALL           COLOR_GRAY
#define COLOR_BODY           0x03E0      // dark green
#define COLOR_HEAD           COLOR_GREEN
#define COLOR_FOOD           COLOR_RED
#define COLOR_HUD_TEXT       COLOR_WHITE
#define COLOR_BOX_BORDER     COLOR_GREEN

//Sounds (the buzz patterns for apple / death are APPLE_PATTERN / DEATH_PATTERN at the top of haptic.c)
#define EAT_TONE_HZ          880
#define EAT_TONE_MS          40
#define DEATH_TONE_HZ        150
#define DEATH_TONE_MS        400

//Message box (start / pause / game over), near the top so the snake stays visible
#define BOX_X                40
#define BOX_Y                30
#define BOX_W                240
#define BOX_H                70

//Text sizes (5x7 font in a 6x8 cell)
#define TEXT_W(scale)        (6 * (scale))


//What's in each square
enum {
    CELL_EMPTY = 0,
    CELL_WALL,
    CELL_BODY,
    CELL_FOOD
};

typedef enum {
    SNAKE_READY,        // board shown, waiting for A
    SNAKE_PLAYING,
    SNAKE_PAUSED,
    SNAKE_GAME_OVER
} snake_state_t;

typedef struct {
    uint8_t x, y;
} cell_t;


//Private state
static uint8_t grid[GRID_H][GRID_W];
static uint8_t level[GRID_H][GRID_W];    // walls of the current level, copied into grid every round
static uint8_t start_x, start_y;         // where the head starts on this level
static uint32_t start_step_ms = START_STEP_MS;   // settings (game.cfg or the defaults)
static uint32_t speed_up_ms   = SPEED_UP_MS;
static uint32_t min_step_ms   = MIN_STEP_MS;
static uint32_t max_step_ms   = MAX_STEP_MS;
static cell_t body[MAX_LENGTH];          // ring buffer, head at body[head_index]
static uint16_t head_index;
static uint16_t length;

static int8_t dir_x, dir_y;              // which way the snake is moving
static int8_t turn_x[TURN_QUEUE_SIZE];   // turns waiting for the next move
static int8_t turn_y[TURN_QUEUE_SIZE];
static int turn_count;
static int8_t last_stick_x, last_stick_y;

static snake_state_t state;
static uint32_t step_timer_ms;           // time since the last move
static uint32_t base_step_ms;            // speed before the gyro adjusts it
static int32_t score;
static int32_t high_score = 0;           // loaded from / saved to hiscore.txt
static bool won;                         // filled the whole board

static uint32_t random_state = 0x12345678;

//Drawing bookkeeping: only squares that changed get redrawn
#define MAX_DIRTY  16
static cell_t dirty[MAX_DIRTY];
static int dirty_count;
static bool full_redraw;
static bool hud_dirty;
static bool box_dirty;


//Random numbers (xorshift). Mixed with the time the player presses A, so every game is different.
static uint32_t random_next(void)
{
    uint32_t x = random_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    random_state = x;
    return x;
}

static void random_mix(uint64_t value)
{
    random_state ^= (uint32_t)value ^ (uint32_t)(value >> 32);

    if (random_state == 0)
    {
        random_state = 0x9E3779B9;   // xorshift gets stuck at 0
    }
}


//Remember that a square needs redrawing
static void mark_dirty(uint8_t x, uint8_t y)
{
    if (full_redraw)
    {
        return;   // everything gets redrawn anyway
    }

    if (dirty_count < MAX_DIRTY)
    {
        dirty[dirty_count].x = x;
        dirty[dirty_count].y = y;
        dirty_count++;
    }
    else
    {
        full_redraw = true;
    }
}


//Put food on a random empty square. Returns false if the board is full.
static bool place_food(void)
{
    uint32_t total_cells = GRID_W * GRID_H;
    uint32_t start = random_next() % total_cells;

    for (uint32_t offset = 0; offset < total_cells; offset++)
    {
        uint32_t index = (start + offset) % total_cells;
        uint8_t x = (uint8_t)(index % GRID_W);
        uint8_t y = (uint8_t)(index / GRID_W);

        if (grid[y][x] == CELL_EMPTY)
        {
            grid[y][x] = CELL_FOOD;
            mark_dirty(x, y);
            return true;
        }
    }

    return false;
}

//Built-in level: a plain border
static void use_default_level(void)
{
    memset(level, CELL_EMPTY, sizeof level);

    for (int x = 0; x < GRID_W; x++)
    {
        level[0][x]          = CELL_WALL;   // top (also the score bar)
        level[GRID_H - 1][x] = CELL_WALL;   // bottom
    }

    for (int y = 0; y < GRID_H; y++)
    {
        level[y][0]          = CELL_WALL;   // left
        level[y][GRID_W - 1] = CELL_WALL;   // right
    }

    start_x = START_X;
    start_y = START_Y;
}

//The snake starts as START_LENGTH squares heading right, so the head and the squares to its left must be free
static bool start_is_clear(int x, int y)
{
    if (y < 1 || y >= GRID_H || x < START_LENGTH - 1 || x >= GRID_W)
    {
        return false;
    }

    for (int i = 0; i < START_LENGTH; i++)
    {
        if (level[y][x - i] != CELL_EMPTY)
        {
            return false;
        }
    }

    return true;
}

//Load level1.txt from the card. Any problem -> the built-in border.
static void load_level(void)
{
    static char text[GAME_FILE_MAX + 1];
    int found_x = -1;
    int found_y = -1;

    use_default_level();

    if (game_file_read(SNAKE_FOLDER, LEVEL_FILE, text, sizeof text) < 0)
    {
        printf("snake: no %s, using the built-in level\n", LEVEL_FILE);
        return;
    }

    memset(level, CELL_EMPTY, sizeof level);

    int x = 0;
    int y = 0;
    int complete_rows = 0;

    for (const char *next = text; *next != '\0'; next++)
    {
        if (*next == '\r')
        {
            continue;
        }

        if (*next == '\n')
        {
            if (x >= GRID_W && y < GRID_H) complete_rows++;
            x = 0;
            y++;
            continue;
        }

        if (x < GRID_W && y < GRID_H)   // longer lines / extra lines are ignored
        {
            if (*next == '#')
            {
                level[y][x] = CELL_WALL;
            }
            else if (*next == 'S')
            {
                found_x = x;
                found_y = y;
            }
        }

        x++;
    }

    if (x >= GRID_W && y < GRID_H) complete_rows++;   // last line without newline
    if (complete_rows != GRID_H)
    {
        printf("snake: incomplete %s, using the built-in level\n", LEVEL_FILE);
        use_default_level();
        return;
    }

    for (int col = 0; col < GRID_W; col++)
    {
        level[0][col] = CELL_WALL;   // row 0 is the score bar, always wall
    }

    if (found_x < 0)
    {
        found_x = START_X;   // no 'S': use the usual spot
        found_y = START_Y;
    }

    int free_cells = 0;
    for (int row = 1; row < GRID_H; row++) {
        for (int col = 0; col < GRID_W; col++) {
            if (level[row][col] == CELL_EMPTY) free_cells++;
        }
    }
    if (free_cells <= START_LENGTH || !start_is_clear(found_x, found_y))
    {
        printf("snake: %s has no room for the snake and food at (%d, %d), using the built-in level\n", LEVEL_FILE, found_x, found_y);
        use_default_level();
        return;
    }

    start_x = (uint8_t)found_x;
    start_y = (uint8_t)found_y;
    printf("snake: loaded %s, start (%d, %d)\n", LEVEL_FILE, found_x, found_y);
}

//Speeds from game.cfg (out-of-range values keep the defaults)
static void load_settings(void)
{
    static game_cfg_t cfg;   // static: holds the whole file

    game_cfg_load(SNAKE_FOLDER, &cfg);
    start_step_ms = (uint32_t)game_cfg_get_int(&cfg, "start_speed_ms", START_STEP_MS, 20, 1000);
    speed_up_ms   = (uint32_t)game_cfg_get_int(&cfg, "speed_up_ms", SPEED_UP_MS, 0, 200);
    min_step_ms   = (uint32_t)game_cfg_get_int(&cfg, "min_speed_ms", MIN_STEP_MS, 20, 1000);

    if (min_step_ms > start_step_ms)
    {
        min_step_ms = start_step_ms;
    }

    max_step_ms = (start_step_ms > MAX_STEP_MS) ? start_step_ms : MAX_STEP_MS;
}

//Set up the walls for a new round
static void build_level(void)
{
    memcpy(grid, level, sizeof grid);
}

//Fresh board, fresh snake
static void reset_round(void)
{
    build_level();

    //snake starts as a short line heading right, head at the level's start square
    for (int i = 0; i < START_LENGTH; i++)
    {
        body[i].x = (uint8_t)(start_x - (START_LENGTH - 1) + i);
        body[i].y = start_y;
        grid[start_y][body[i].x] = CELL_BODY;
    }

    head_index = START_LENGTH - 1;
    length     = START_LENGTH;
    dir_x      = 1;
    dir_y      = 0;
    turn_count = 0;
    last_stick_x = 0;
    last_stick_y = 0;

    score         = 0;
    won           = false;
    base_step_ms  = start_step_ms;
    step_timer_ms = 0;

    full_redraw = true;   // set before place_food so it doesn't fill the dirty list
    dirty_count = 0;
    hud_dirty   = true;
    place_food();
}


//Turning: queue up to 2 turns so quick stick flicks between moves aren't lost
static void queue_turn(int8_t want_x, int8_t want_y)
{
    //compare against the last turn already planned (or the current direction)
    int8_t last_x = (turn_count > 0) ? turn_x[turn_count - 1] : dir_x;
    int8_t last_y = (turn_count > 0) ? turn_y[turn_count - 1] : dir_y;

    if (want_x == last_x && want_y == last_y)
    {
        return;   // already going that way
    }

    if (want_x == -last_x && want_y == -last_y)
    {
        return;   // straight back into yourself
    }

    if (turn_count < TURN_QUEUE_SIZE)
    {
        turn_x[turn_count] = want_x;
        turn_y[turn_count] = want_y;
        turn_count++;
    }
}

//Left stick -> up / down / left / right. Only acts when the stick is newly pushed a way.
static void read_stick(const game_input_t *in)
{
    int stick_x = in->left_x;
    int stick_y = in->left_y * STICK_UP_SIGN;
    int8_t want_x = 0;
    int8_t want_y = 0;

    if (abs(stick_x) >= STICK_TURN && abs(stick_x) >= abs(stick_y))
    {
        want_x = (stick_x > 0) ? 1 : -1;
    }
    else if (abs(stick_y) >= STICK_TURN)
    {
        want_y = (stick_y > 0) ? -1 : 1;   // stick up = up the screen (smaller y)
    }

    bool pushed = (want_x != 0 || want_y != 0);
    bool changed = (want_x != last_stick_x || want_y != last_stick_y);

    if (pushed && changed)
    {
        queue_turn(want_x, want_y);
    }

    last_stick_x = want_x;
    last_stick_y = want_y;
}

//How long each move takes right now. Tilting forward speeds up, tilting back slows down.
static uint32_t current_step_ms(const game_input_t *in)
{
    int32_t step_ms = (int32_t)base_step_ms;

    if (in->gyro_ok)
    {
        int32_t tilt = (int32_t)in->tilt_y * TILT_SPEED_SIGN;   // + = tilted forward, -127..127
        step_ms -= step_ms * tilt * TILT_SPEED_PERCENT / (100 * 127);
    }

    if (step_ms < (int32_t)min_step_ms)
    {
        step_ms = (int32_t)min_step_ms;
    }

    if (step_ms > (int32_t)max_step_ms)
    {
        step_ms = (int32_t)max_step_ms;
    }

    return (uint32_t)step_ms;
}


//The round is over (crashed, or filled the board)
static void game_over(bool board_full)
{
    state     = SNAKE_GAME_OVER;
    won       = board_full;
    box_dirty = true;

    //feedback first: saving to the SD card below can take a while (much longer with no card)
    audio_play_tone(DEATH_TONE_HZ, DEATH_TONE_MS);
    haptic_death();   // long double buzz when you crash

    if (score > high_score)
    {
        high_score = score;
        hud_dirty  = true;

        if (game_high_score_save(SNAKE_FOLDER, high_score))
        {
            printf("snake: saved high score %ld to %s/hiscore.txt\n", (long)high_score, SNAKE_FOLDER);
        }
        else
        {
            printf("snake: couldn't save the high score (no SD card?)\n");
        }
    }
}

//Move the snake one square
static void step_snake(void)
{
    //take the next planned turn
    if (turn_count > 0)
    {
        dir_x = turn_x[0];
        dir_y = turn_y[0];

        for (int i = 1; i < turn_count; i++)
        {
            turn_x[i - 1] = turn_x[i];
            turn_y[i - 1] = turn_y[i];
        }

        turn_count--;
    }

    cell_t head = body[head_index];
    uint8_t new_x = (uint8_t)((head.x + dir_x + GRID_W) % GRID_W);   // wraps if a level has no wall there
    uint8_t new_y = (uint8_t)((head.y + dir_y + GRID_H) % GRID_H);

    uint16_t tail_index = (uint16_t)((head_index + MAX_LENGTH - length + 1) % MAX_LENGTH);
    cell_t tail = body[tail_index];

    uint8_t target = grid[new_y][new_x];
    bool eating = (target == CELL_FOOD);
    bool into_tail = (new_x == tail.x && new_y == tail.y && !eating);   // tail moves out of the way

    //crash?
    if (target == CELL_WALL || (target == CELL_BODY && !into_tail))
    {
        game_over(false);
        return;
    }

    //not eating: the tail moves up
    if (!eating)
    {
        grid[tail.y][tail.x] = CELL_EMPTY;
        mark_dirty(tail.x, tail.y);
        length--;
    }

    //old head becomes body, new head goes in front
    mark_dirty(head.x, head.y);

    head_index = (uint16_t)((head_index + 1) % MAX_LENGTH);
    body[head_index].x = new_x;
    body[head_index].y = new_y;
    grid[new_y][new_x] = CELL_BODY;
    length++;
    mark_dirty(new_x, new_y);

    //ate the food
    if (eating)
    {
        score++;
        hud_dirty = true;

        if (base_step_ms > min_step_ms + speed_up_ms)
        {
            base_step_ms -= speed_up_ms;
        }
        else
        {
            base_step_ms = min_step_ms;
        }

        audio_play_tone(EAT_TONE_HZ, EAT_TONE_MS);
        haptic_apple();   // short buzz for each apple

        if (!place_food())
        {
            game_over(true);   // no empty squares left
        }
    }
}

//Leave to the menu (make sure nothing keeps beeping or buzzing)
static bool leave_to_menu(void)
{
    audio_stop();
    haptic_stop();
    return false;
}


//Drawing helpers
static void draw_cell(uint8_t x, uint8_t y)
{
    int px = x * CELL_PX;
    int py = y * CELL_PX;
    bool is_head = (x == body[head_index].x && y == body[head_index].y);

    switch (grid[y][x])
    {
        case CELL_WALL:
            display_fill_rect(px, py, CELL_PX, CELL_PX, COLOR_WALL);
            break;

        case CELL_BODY:
            display_fill_rect(px, py, CELL_PX, CELL_PX, COLOR_BG);    // 1 px gap between segments
            display_fill_rect(px + 1, py + 1, CELL_PX - 2, CELL_PX - 2, is_head ? COLOR_HEAD : COLOR_BODY);
            break;

        case CELL_FOOD:
            display_fill_rect(px, py, CELL_PX, CELL_PX, COLOR_BG);
            display_fill_rect(px + 2, py + 2, CELL_PX - 4, CELL_PX - 4, COLOR_FOOD);
            break;

        default:
            display_fill_rect(px, py, CELL_PX, CELL_PX, COLOR_BG);
            break;
    }
}

static void draw_board(void)
{
    display_fill_screen(COLOR_BG);

    for (uint8_t y = 0; y < GRID_H; y++)
    {
        for (uint8_t x = 0; x < GRID_W; x++)
        {
            if (grid[y][x] != CELL_EMPTY)
            {
                draw_cell(x, y);
            }
        }
    }
}

static void draw_text_centered(int y, const char *text, uint16_t fg, uint8_t scale)
{
    int text_w = (int)strlen(text) * TEXT_W(scale);
    display_draw_text((DISPLAY_WIDTH - text_w) / 2, y, text, fg, COLOR_BG, scale);
}

//Score bar in row 0
static void draw_hud(void)
{
    char score_text[16];
    char high_text[16];

    snprintf(score_text, sizeof score_text, "SCORE %03ld", (long)score);
    snprintf(high_text, sizeof high_text, "HI %03ld", (long)high_score);

    display_fill_rect(0, 0, DISPLAY_WIDTH, CELL_PX, COLOR_WALL);
    display_draw_text(4, 1, score_text, COLOR_HUD_TEXT, COLOR_WALL, 1);

    int high_w = (int)strlen(high_text) * TEXT_W(1);
    display_draw_text(DISPLAY_WIDTH - 4 - high_w, 1, high_text, COLOR_HUD_TEXT, COLOR_WALL, 1);
}

//Message box for ready / paused / game over
static void draw_box(void)
{
    char line[24];

    display_fill_rect(BOX_X, BOX_Y, BOX_W, BOX_H, COLOR_BOX_BORDER);
    display_fill_rect(BOX_X + 2, BOX_Y + 2, BOX_W - 4, BOX_H - 4, COLOR_BG);

    switch (state)
    {
        case SNAKE_READY:
            draw_text_centered(BOX_Y + 12, "SNAKE", COLOR_HEAD, 2);
            draw_text_centered(BOX_Y + 36, "STICK: TURN  TILT: SPEED", COLOR_HUD_TEXT, 1);
            draw_text_centered(BOX_Y + 50, "A: START  B: MENU", COLOR_HUD_TEXT, 1);
            break;

        case SNAKE_PAUSED:
            draw_text_centered(BOX_Y + 12, "PAUSED", COLOR_HUD_TEXT, 2);
            draw_text_centered(BOX_Y + 44, "A: RESUME  B: MENU", COLOR_HUD_TEXT, 1);
            break;

        case SNAKE_GAME_OVER:
            draw_text_centered(BOX_Y + 12, won ? "YOU WIN!" : "GAME OVER", won ? COLOR_HEAD : COLOR_FOOD, 2);
            snprintf(line, sizeof line, "SCORE %03ld", (long)score);
            draw_text_centered(BOX_Y + 36, line, COLOR_HUD_TEXT, 1);
            draw_text_centered(BOX_Y + 50, "A: AGAIN  B: MENU", COLOR_HUD_TEXT, 1);
            break;

        default:
            break;
    }
}


//Setup a new round of snake (called when it's picked in the menu)
void snake_start(void)
{
    //files are read once per visit, so a card edited on a PC is picked up next time
    load_settings();
    load_level();

    int32_t saved_score;
    if (game_high_score_load(SNAKE_FOLDER, &saved_score) && saved_score > high_score)
    {
        high_score = saved_score;
    }

    random_mix(time_us_64());
    reset_round();

    state     = SNAKE_READY;
    box_dirty = true;
}

//Move snake forward one frame. Returns false to go back to the menu.
bool snake_update(const game_input_t *in, uint32_t dt_ms)
{
    switch (state)
    {
        case SNAKE_READY:
        {
            if (in->pressed & BTN_GO)
            {
                random_mix(time_us_64());
                state         = SNAKE_PLAYING;
                step_timer_ms = 0;
                full_redraw   = true;   // clears the message box
            }
            else if (in->pressed & BTN_BACK)
            {
                return leave_to_menu();
            }
            break;
        }

        case SNAKE_PLAYING:
        {
            if (in->pressed & BTN_BACK)
            {
                state     = SNAKE_PAUSED;
                box_dirty = true;
                break;
            }

            read_stick(in);

            uint32_t step_ms = current_step_ms(in);
            int steps = 0;
            step_timer_ms += dt_ms;

            while (step_timer_ms >= step_ms && steps < MAX_STEPS_PER_FRAME && state == SNAKE_PLAYING)
            {
                step_timer_ms -= step_ms;
                step_snake();
                steps++;
            }

            if (step_timer_ms > step_ms)
            {
                step_timer_ms = step_ms;   // don't build up a backlog after a slow frame
            }
            break;
        }

        case SNAKE_PAUSED:
        {
            if (in->pressed & BTN_GO)
            {
                state       = SNAKE_PLAYING;
                full_redraw = true;   // clears the message box
            }
            else if (in->pressed & BTN_BACK)
            {
                return leave_to_menu();
            }
            break;
        }

        case SNAKE_GAME_OVER:
        {
            if (in->pressed & BTN_GO)
            {
                random_mix(time_us_64());
                reset_round();
                state = SNAKE_PLAYING;
            }
            else if (in->pressed & BTN_BACK)
            {
                return leave_to_menu();
            }
            break;
        }
    }

    return true;
}

//Draw snake: only the squares that changed, unless the whole board needs it
void snake_draw(void)
{
    if (full_redraw)
    {
        draw_board();
        full_redraw = false;
        dirty_count = 0;
        hud_dirty   = true;
        box_dirty   = (state != SNAKE_PLAYING);
    }
    else
    {
        for (int i = 0; i < dirty_count; i++)
        {
            draw_cell(dirty[i].x, dirty[i].y);
        }

        dirty_count = 0;
    }

    if (hud_dirty)
    {
        draw_hud();
        hud_dirty = false;
    }

    if (box_dirty)
    {
        draw_box();
        box_dirty = false;
    }
}
