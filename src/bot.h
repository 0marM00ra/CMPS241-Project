#ifndef BOT_H
#define BOT_H

#include "board.h"

/* Hard-level bot. Looks at the board and picks the best line to draw.
 * The move it returns is always legal (an undrawn line between two
 * neighbouring dots), with the top/left dot first.
 *
 * Strategy, in order:
 *   1. Take any box that can be completed, except when it is better to
 *      leave the last two boxes of a chain to keep control (double-dealing).
 *   2. Otherwise play a "safe" line that does not give a box a third side.
 *   3. If no safe line is left, sacrifice the fewest possible boxes. */
Move bot_choose_move(const Board *b);

#endif
