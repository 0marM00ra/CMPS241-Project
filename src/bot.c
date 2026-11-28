#include "bot.h"

#include <stdbool.h>
#include <stdlib.h>

/* the board has 5*5 horizontal + 4*6 vertical = 49 lines */
#define MAX_LINES (DOT_ROWS * BOX_COLS + BOX_ROWS * DOT_COLS)

/* ---------- small helpers ---------- */

/* how many of the 4 sides of box (r, c) are drawn */
static int box_sides(const Board *b, int r, int c)
{
    return b->h[r][c] + b->h[r + 1][c] + b->v[r][c] + b->v[r][c + 1];
}

static bool line_drawn(const Board *b, Move m)
{
    return (m.r1 == m.r2) ? b->h[m.r1][m.c1] : b->v[m.r1][m.c1];
}

/* the (up to 2) boxes that touch line m; returns how many exist */
static int boxes_of_line(Move m, int rs[2], int cs[2])
{
    int n = 0;
    if (m.r1 == m.r2) {                 /* horizontal: box above and below */
        if (m.r1 > 0)        { rs[n] = m.r1 - 1; cs[n] = m.c1; n++; }
        if (m.r1 < BOX_ROWS) { rs[n] = m.r1;     cs[n] = m.c1; n++; }
    } else {                            /* vertical: box left and right */
        if (m.c1 > 0)        { rs[n] = m.r1; cs[n] = m.c1 - 1; n++; }
        if (m.c1 < BOX_COLS) { rs[n] = m.r1; cs[n] = m.c1;     n++; }
    }
    return n;
}

/* the first undrawn side of box (r, c), skipping the line "skip" if given */
static Move missing_side(const Board *b, int r, int c, const Move *skip)
{
    Move sides[4] = {
        { r,     c,     r,     c + 1 },  /* top    */
        { r + 1, c,     r + 1, c + 1 },  /* bottom */
        { r,     c,     r + 1, c     },  /* left   */
        { r,     c + 1, r + 1, c + 1 }   /* right  */
    };
    for (int i = 0; i < 4; i++) {
        bool is_skip = skip && sides[i].r1 == skip->r1 && sides[i].c1 == skip->c1 &&
                       sides[i].r2 == skip->r2 && sides[i].c2 == skip->c2;
        if (!is_skip && !line_drawn(b, sides[i])) {
            return sides[i];
        }
    }
    return sides[0]; /* not reached when the box has a free side */
}

/* every undrawn line on the board; returns how many */
static int list_moves(const Board *b, Move out[MAX_LINES])
{
    int n = 0;
    for (int r = 0; r < DOT_ROWS; r++) {
        for (int c = 0; c < BOX_COLS; c++) {
            if (!b->h[r][c]) {
                Move m = { r, c, r, c + 1 };
                out[n++] = m;
            }
        }
    }
    for (int r = 0; r < BOX_ROWS; r++) {
        for (int c = 0; c < DOT_COLS; c++) {
            if (!b->v[r][c]) {
                Move m = { r, c, r + 1, c };
                out[n++] = m;
            }
        }
    }
    return n;
}

/* draws line m on a scratch board; returns how many boxes it completed */
static int draw(Board *b, Move m)
{
    board_draw_line(b, m);
    int rs[2], cs[2];
    int n = boxes_of_line(m, rs, cs);
    int completed = 0;
    for (int i = 0; i < n; i++) {
        if (box_sides(b, rs[i], cs[i]) == 4) {
            completed++;
        }
    }
    return completed;
}

/* finds a box with exactly 3 sides (one line away from being taken) */
static bool find_capturable(const Board *b, int *br, int *bc)
{
    for (int r = 0; r < BOX_ROWS; r++) {
        for (int c = 0; c < BOX_COLS; c++) {
            if (box_sides(b, r, c) == 3) {
                *br = r;
                *bc = c;
                return true;
            }
        }
    }
    return false;
}

static int count_capturable(const Board *b)
{
    int n = 0;
    for (int r = 0; r < BOX_ROWS; r++) {
        for (int c = 0; c < BOX_COLS; c++) {
            if (box_sides(b, r, c) == 3) {
                n++;
            }
        }
    }
    return n;
}

/* keeps taking every box that can be taken (like a greedy player would);
 * changes b and returns how many boxes were taken */
static int take_all(Board *b)
{
    int taken = 0;
    int r, c;
    while (find_capturable(b, &r, &c)) {
        taken += draw(b, missing_side(b, r, c, NULL));
    }
    return taken;
}

/* a line is safe if it does not give any box its third side */
static bool is_safe(const Board *b, Move m)
{
    int rs[2], cs[2];
    int n = boxes_of_line(m, rs, cs);
    for (int i = 0; i < n; i++) {
        if (box_sides(b, rs[i], cs[i]) >= 2) {
            return false;
        }
    }
    return true;
}

/* how many boxes the opponent gets if we draw m and they take everything */
static int boxes_given_away(const Board *b, Move m)
{
    Board t = *b;
    draw(&t, m);
    return take_all(&t);
}

/* the fewest boxes we can be forced to give away from this position
 * (the smallest chain/loop left on the board) */
static int smallest_sacrifice(const Board *b)
{
    Move moves[MAX_LINES];
    int n = list_moves(b, moves);
    int best = TOTAL_BOXES + 1;
    for (int i = 0; i < n; i++) {
        int given = boxes_given_away(b, moves[i]);
        if (given < best) {
            best = given;
        }
    }
    return best;
}

/* ---------- step 1: taking boxes, with double-dealing ---------- */

/* If the only thing left to take is a chain of exactly 2 boxes, and every
 * other part of the board is a long chain (3+ boxes), we leave those 2
 * boxes for the opponent instead. They take 2, but then they have to open
 * the next long chain for us, so we keep control of the rest of the game.
 * Returns true and sets *out if this "double-deal" move should be played. */
static bool double_deal(const Board *b, int xr, int xc, Move *out)
{
    if (count_capturable(b) != 1) {
        return false;
    }

    /* X is the box with 3 sides; m1 is its open side */
    Move m1 = missing_side(b, xr, xc, NULL);

    /* Y is the box on the other side of m1; it must have exactly 2 sides */
    int rs[2], cs[2];
    int n = boxes_of_line(m1, rs, cs);
    int yr = -1, yc = -1;
    for (int i = 0; i < n; i++) {
        if (rs[i] != xr || cs[i] != xc) {
            yr = rs[i];
            yc = cs[i];
        }
    }
    if (yr < 0 || box_sides(b, yr, yc) != 2) {
        return false;
    }

    /* taking everything must give exactly these 2 boxes and then leave us
     * with no safe line (otherwise there is no control to fight for) */
    Board after = *b;
    if (take_all(&after) != 2) {
        return false;
    }
    Move rest[MAX_LINES];
    int left = list_moves(&after, rest);
    if (left == 0) {
        return false;
    }
    for (int i = 0; i < left; i++) {
        if (is_safe(&after, rest[i])) {
            return false;
        }
    }

    /* only worth it if whatever the opponent opens next is a long chain */
    if (smallest_sacrifice(&after) < 3) {
        return false;
    }

    /* draw Y's other open side: X and Y now both have 3 sides and share m1 */
    *out = missing_side(b, yr, yc, &m1);
    return true;
}

/* ---------- the bot ---------- */

Move bot_choose_move(const Board *b)
{
    Move moves[MAX_LINES];
    int n = list_moves(b, moves);

    /* 1. a box can be taken */
    int xr, xc;
    if (find_capturable(b, &xr, &xc)) {
        Move m;
        if (double_deal(b, xr, xc, &m)) {
            return m;
        }
        return missing_side(b, xr, xc, NULL);
    }

    /* 2. play a safe line, picked at random so games are not all the same */
    Move safe[MAX_LINES];
    int n_safe = 0;
    for (int i = 0; i < n; i++) {
        if (is_safe(b, moves[i])) {
            safe[n_safe++] = moves[i];
        }
    }
    if (n_safe > 0) {
        return safe[rand() % n_safe];
    }

    /* 3. no safe line: give away as few boxes as possible. On a tie, prefer
     * the line that leaves more separate 3-sided boxes, because then the
     * opponent cannot use the double-deal trick on us. */
    int best = 0;
    int best_given = TOTAL_BOXES + 1;
    int best_split = -1;
    for (int i = 0; i < n; i++) {
        int given = boxes_given_away(b, moves[i]);
        Board t = *b;
        draw(&t, moves[i]);
        int split = count_capturable(&t);
        if (given < best_given || (given == best_given && split > best_split)) {
            best = i;
            best_given = given;
            best_split = split;
        }
    }
    return moves[best];
}
