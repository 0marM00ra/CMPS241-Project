# Dots and Boxes (C)

A console-based Dots and Boxes game written in C for CMPS 241, designed to run on Alpine Linux inside a virtual machine.

## Sprint 1: Two-Player Game

- 4x5 grid of boxes (5 rows x 6 columns of dots)
- Players A and B take turns drawing a line between two adjacent dots
- Completing a box awards it to the player (their initial appears inside it) and gives them another turn
- The game ends when all 20 boxes are claimed; the player with the most boxes wins

## Sprint 2: Hard-Level Bot

- At the start, choose **1** for two players or **2** to play against the bot (the bot is Player B)
- The bot only makes legal moves and follows the same rules as a human
- Strategy and complexity analysis: see [STRATEGY.md](STRATEGY.md)

## Sprint 3: Network Play and Multithreading

- Two players can play on **two separate machines** over TCP (port 5555)
  - On the first machine choose **3** (host). It becomes Player A and waits for a connection
  - On the second machine choose **4** (join) and type the host's IP address. It becomes Player B
- Each machine keeps its own copy of the board; only moves are sent, as text lines `MOVE r1 c1 r2 c2`.
  `BYE` tells the other side the player is leaving
- **Multithreading:** while the main thread reads the keyboard, a second **receiver thread** waits
  for the opponent's moves on the socket and applies them as they arrive
- **Locks:** both threads change the same game and write to the same socket, so every access is
  inside a `pthread_mutex_lock` / `pthread_mutex_unlock` critical section

## Build

    make

## Run

    ./dotsboxes

## How to play

On your turn, enter the row and column of the first dot, then the second dot:

    0 0 0 1

This draws a horizontal line between dot (0,0) and dot (0,1).

## Project structure

| File | Purpose |
|---|---|
| `src/board.h`, `src/board.c` | Grid data, drawing the board, validating and drawing lines, checking whether a box is complete |
| `src/game.h`, `src/game.c` | Turns, awarding boxes, scores, game loop and winner |
| `src/bot.h`, `src/bot.c` | Hard-level bot: chooses the bot's moves |
| `src/input.h`, `src/input.c` | Reading and validating player input and the mode menu |
| `src/net.h`, `src/net.c` | Sockets: host (`socket`/`bind`/`listen`/`accept`), join (`connect`), send and read lines |
| `src/netgame.h`, `src/netgame.c` | Network game: receiver thread, shared state protected by a mutex |
| `src/main.c` | Entry point; asks for the mode, starts a game and offers a rematch |
| `Makefile` | Builds `dotsboxes` (linked with `-pthread`) |

## Debugging

    valgrind --leak-check=full ./dotsboxes
    gdb ./dotsboxes

## License

MIT. See [LICENSE](LICENSE).
