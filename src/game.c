#include "game.h"

#include <stdio.h>

#include "bot.h"
#include "input.h"

#define SEPARATOR "***********************************************************************"

void game_init(Game *g, bool vs_bot)
{
    board_init(&g->board);
    g->current = 'A';
    g->score_a = 0;
    g->score_b = 0;
    g->bot = vs_bot ? 'B' : NO_OWNER;
}

/* "Player B" or "Player B (bot)" */
static const char *player_label(const Game *g, char player)
{
    if (player == g->bot) {
        return "Player B (bot)";
    }
    return (player == 'A') ? "Player A" : "Player B";
}

/* gives box (r, c) to the current player if it is now complete
   returns 1 if the box was claimed, 0 if not */
static int try_claim(Game *g, int r, int c)
{
    /* boxes next to the edge of the board don't exist, so skip them */
    if (r < 0 || r >= BOX_ROWS || c < 0 || c >= BOX_COLS) {
        return 0;
    }
    /* skip boxes that are already taken or still missing a side */
    if (g->board.owner[r][c] != NO_OWNER || !board_box_complete(&g->board, r, c)) {
        return 0;
    }

    g->board.owner[r][c] = g->current;
    if (g->current == 'A') {
        g->score_a++;
    } else {
        g->score_b++;
    }
    return 1;
}

int game_apply_move(Game *g, Move m)
{
    board_draw_line(&g->board, m);

    /* a line touches at most 2 boxes, so only check those */
    int completed = 0;
    if (m.r1 == m.r2) {
        completed += try_claim(g, m.r1 - 1, m.c1); /* box above */
        completed += try_claim(g, m.r1, m.c1);     /* box below */
    } else {
        completed += try_claim(g, m.r1, m.c1 - 1); /* box to the left */
        completed += try_claim(g, m.r1, m.c1);     /* box to the right */
    }

    /* Completing a box earns another turn */
    if (completed == 0) {
        g->current = (g->current == 'A') ? 'B' : 'A';
    }
    return completed;
}

/* the game ends when every box has an owner */
bool game_is_over(const Game *g)
{
    return g->score_a + g->score_b == TOTAL_BOXES;
}

void game_print_scores(const Game *g)
{
    printf("%s\n", SEPARATOR);
    printf("%s score: %d\n", player_label(g, 'A'), g->score_a);
    printf("%s score: %d\n", player_label(g, 'B'), g->score_b);
    printf("%s\n", SEPARATOR);
}

/* shows the final board, the scores and who won */
void game_print_result(const Game *g)
{
    printf("\nGame over!\n");
    board_print(&g->board);
    game_print_scores(g);

    if (g->score_a > g->score_b) {
        printf("%s wins %d to %d!\n", player_label(g, 'A'), g->score_a, g->score_b);
    } else if (g->score_b > g->score_a) {
        printf("%s wins %d to %d!\n", player_label(g, 'B'), g->score_b, g->score_a);
    } else {
        printf("It's a tie, %d to %d!\n", g->score_a, g->score_b);
    }
}

bool game_play(Game *g)
{
    while (!game_is_over(g)) {
        board_print(&g->board);

        Move m;
        if (g->current == g->bot) {
            /* bot's turn: pick a move and double-check it is legal */
            m = bot_choose_move(&g->board);
            if (board_check_move(&g->board, &m) != MOVE_OK) {
                printf("Bot error: it chose an illegal move.\n");
                return false;
            }
            printf("%s's turn. It connects %d %d to %d %d\n",
                   player_label(g, g->current), m.r1, m.c1, m.r2, m.c2);
        } else {
            /* ask the current player for a move (already checked by input.c) */
            if (!input_read_move(&g->board, g->current, &m)) {
                return false;   /* input ended, so stop the game */
            }
        }

        int completed = game_apply_move(g, m);
        game_print_scores(g);
        /* if they completed a box the turn did not switch, so current is still them */
        if (completed > 0 && !game_is_over(g)) {
            printf("%s completed %d box%s and plays again!\n",
                   player_label(g, g->current), completed, completed == 1 ? "" : "es");
        }
    }
    return true;
}
