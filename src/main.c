#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "game.h"
#include "input.h"
#include "netgame.h"

int main(void)
{
    printf("=== Dots and Boxes ===\n");
    printf("Draw lines between neighbouring dots. Complete a box to claim it\n");
    printf("and play again. The player with the most boxes wins.\n\n");

    /* the bot picks between equally good moves at random */
    srand((unsigned)time(NULL));

    /* play one game, then ask if they want another */
    do {
        int mode = input_read_mode();
        if (mode == 0) {
            return 0;   /* input ended */
        }

        if (mode == 3 || mode == 4) {
            /* network game: 3 = host (Player A), 4 = join (Player B) */
            if (!netgame_play(mode == 3)) {
                return 0;   /* input ended */
            }
        } else {
            Game game;
            game_init(&game, mode == 2);

            /* false means the input ended early, so just quit */
            if (!game_play(&game)) {
                return 0;
            }
            game_print_result(&game);
        }
    } while (input_ask_play_again());

    printf("Thanks for playing!\n");
    return 0;
}
