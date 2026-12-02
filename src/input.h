#ifndef INPUT_H
#define INPUT_H

#include <stdbool.h>
#include <stddef.h>

#include "board.h"

/* keeps asking the player until they enter a valid move, then stores it in out
   returns false if the input ended (like Ctrl+D) */
bool input_read_move(const Board *b, char player, Move *out);

/* turns a line like "0 0 0 1" into a move (only checks that it is 4 numbers)
   returns false if the line is not exactly four numbers */
bool input_parse_move(const char *line, Move *out);

/* prints the prompt (if not NULL) and reads one line into buf without the newline
   returns false if the input ended */
bool input_read_text(const char *prompt, char *buf, size_t size);

/* shows the mode menu and returns 1 (two players), 2 (against the bot),
   3 (host a network game) or 4 (join a network game)
   returns 0 if the input ended */
int input_read_mode(void);

/* asks "Play again?" and returns true for y, false for n */
bool input_ask_play_again(void);

#endif
