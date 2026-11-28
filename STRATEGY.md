# Hard-Level Bot: Strategy and Complexity

The bot plays as Player B. Its code is in `src/bot.c`, and its only public function is
`Move bot_choose_move(const Board *b)`.

## Key ideas

- **Sides of a box.** A box with 3 drawn sides can be taken by whoever plays next.
  Drawing the 3rd side of a box "gives it away".
- **Safe line.** A line that does not give any box its 3rd side.
- **Chain.** Once safe lines run out, the board splits into chains (boxes joined in a row).
  Opening a chain lets the opponent take all of it.
- **Control.** The player who is *not* forced to open the next chain usually wins, because
  the opponent has to keep feeding them chains.

## The strategy (checked in this order every turn)

### 1. Take boxes, unless double-dealing is better
If some box has 3 sides, the bot takes it, completing the box and playing again.

**Exception: double-dealing.** Suppose the only boxes left to take are the last **2 boxes of a
chain**, and every other part of the board is a **long chain (3+ boxes)**. Then the bot does
*not* take them. It draws the far side of the second box instead, so both boxes have 3 sides
and share one open line. The opponent takes those 2 boxes with one line, but then must open
the next long chain for the bot. The bot gives up 2 boxes to win every long chain after that.

### 2. Otherwise, play a safe line
If no box can be taken, the bot plays a random **safe** line. Picking at random makes each
game different, and a safe line never hands the opponent anything.

### 3. No safe line left: sacrifice as little as possible
For every remaining line, the bot simulates drawing it and letting the opponent take everything
they can, then picks the line that gives away **the fewest boxes**, i.e. it opens the smallest
chain. On a tie, it prefers the line that leaves the boxes split apart, for example the middle
line of a 2-chain, so the opponent cannot double-deal back.

### Always legal
The bot only ever picks from the list of undrawn lines between neighbouring dots. As a second
safety net, `game.c` runs every bot move through the same `board_check_move` used for human
input.

## Complexity

Let **B** be the number of boxes and **L** the number of lines. For an n×m grid of boxes,
B = nm and L = n(m+1) + m(n+1) ≈ 2nm, so **L = O(B)**. Our board has B = 20 and L = 49.

| Operation | Cost | Why |
|---|---|---|
| Count the sides of one box | O(1) | 4 array lookups |
| Is a line safe? | O(1) | At most 2 neighbouring boxes |
| Find a takeable box | O(B) | Scan all boxes |
| List all undrawn lines | O(L) | Scan all lines |
| `take_all` (opponent takes everything) | O(L·B) | At most L lines drawn, each needing an O(B) scan |
| Step 1: take a box | O(B) | One scan |
| Step 1: double-deal check | O(L²·B) | Tries every line (L), each followed by `take_all` (L·B) |
| Step 2: safe line | O(L) | Check every line |
| Step 3: smallest sacrifice | O(L²·B) | Tries every line, each followed by `take_all` |
| **One bot move (worst case)** | **O(L²·B) = O(B³)** | Dominated by steps 1 and 3 |
| **Whole game** | **O(L³·B) = O(B⁴)** | At most L bot moves |

**Memory:** O(L). The bot keeps only a few copies of the board (each about 70 bytes) and a
list of at most 49 moves. It uses no recursion and no `malloc`.

On our board, one worst-case move is about 49² × 20 ≈ 48,000 simple steps, which is instant.
For comparison, searching the full game tree (minimax) would need up to 49! ≈ 6 × 10⁶² move
sequences, which is impossible. This is why we use a rule-based chain strategy instead.

## Test results

We tested the bot against other strategies over many games, with the bot going first in half
of them, and checked every move for legality:

| Opponent | Games | Bot wins | Bot losses | Ties |
|---|---|---|---|---|
| Random moves | 1000 | 1000 | 0 | 0 |
| Greedy (takes boxes, plays safe lines when it can) | 1000 | 932 | 49 | 19 |
| Same bot without double-dealing | 2000 | 1411 | 531 | 58 |

The bot made **0 illegal moves** in all 4,000 games. The last row shows that double-dealing
alone turns a roughly even matchup into a 71% win rate.
