#include "netgame.h"

#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>

#include "board.h"
#include "game.h"
#include "input.h"
#include "net.h"

#define MSG_SIZE 64

/* Everything the two threads share.
 *   - the main thread reads the keyboard and sends our moves
 *   - the receiver thread reads the opponent's moves from the socket
 * Both threads change the game and write to the socket, so every access to
 * this struct happens while holding "lock" (the critical section). */
typedef struct {
    Game game;
    int sock;
    char me;              /* 'A' (host) or 'B' (joined) */
    bool opponent_left;   /* the other player quit or the connection broke */
    bool sent_bye;        /* we already told the other side we are leaving */
    pthread_mutex_t lock;
} NetGame;

/* tells the player what happens next (call while holding the lock) */
static void print_turn(const NetGame *ng)
{
    if (ng->game.current == ng->me) {
        printf("Your turn (Player %c). Enter the row and column of the first dot "
               "(e.g., A0 -> 0 0) and second dot: ", ng->me);
    } else {
        printf("Waiting for Player %c (your opponent) to move...\n", ng->game.current);
    }
    fflush(stdout);
}

/* after a move: scores, then either the result or the board and next turn
   (call while holding the lock) */
static void print_after_move(const NetGame *ng, char mover, int completed)
{
    game_print_scores(&ng->game);

    if (game_is_over(&ng->game)) {
        game_print_result(&ng->game);
        if (ng->game.score_a != ng->game.score_b) {
            char winner = (ng->game.score_a > ng->game.score_b) ? 'A' : 'B';
            printf("%s\n", winner == ng->me ? "You win!" : "You lose!");
        }
        return;
    }

    if (completed > 0) {
        printf("Player %c completed %d box%s and plays again!\n",
               mover, completed, completed == 1 ? "" : "es");
    }
    board_print(&ng->game.board);
    print_turn(ng);
}

/* sends "BYE" once so the other side's receiver thread can stop
   (call while holding the lock) */
static void say_bye(NetGame *ng)
{
    if (!ng->sent_bye) {
        net_send_line(ng->sock, "BYE\n");
        ng->sent_bye = true;
    }
}

/* receiver thread: waits for messages from the opponent */
static void *receive_moves(void *arg)
{
    NetGame *ng = (NetGame *)arg;
    char line[MSG_SIZE];

    /* read() blocks here without holding the lock,
       so the main thread can keep using the game meanwhile */
    while (net_read_line(ng->sock, line, sizeof line)) {
        pthread_mutex_lock(&ng->lock);

        /* the opponent is leaving: answer BYE so their thread can stop too */
        if (strcmp(line, "BYE") == 0) {
            say_bye(ng);
            if (!game_is_over(&ng->game)) {
                ng->opponent_left = true;
                printf("\nYour opponent left the game. Press Enter to continue.\n");
                fflush(stdout);
            }
            pthread_mutex_unlock(&ng->lock);
            return NULL;
        }

        /* a move: "MOVE r1 c1 r2 c2". Check it like a move typed on this machine */
        Move m;
        char mover = ng->game.current;
        if (strncmp(line, "MOVE ", 5) == 0 && input_parse_move(line + 5, &m) &&
            mover != ng->me && !game_is_over(&ng->game) &&
            board_check_move(&ng->game.board, &m) == MOVE_OK) {
            int completed = game_apply_move(&ng->game, m);
            printf("\nPlayer %c (your opponent) connects %d %d to %d %d\n",
                   mover, m.r1, m.c1, m.r2, m.c2);
            print_after_move(ng, mover, completed);
            if (game_is_over(&ng->game)) {
                printf("Press Enter to continue.\n");
                fflush(stdout);
            }
        } else {
            printf("\nIgnored a bad message from the opponent: %s\n", line);
        }

        fflush(stdout);
        pthread_mutex_unlock(&ng->lock);
    }

    /* read() failed: the connection was closed without a BYE */
    pthread_mutex_lock(&ng->lock);
    ng->sent_bye = true;   /* nobody is listening anymore, so don't send */
    if (!game_is_over(&ng->game) && !ng->opponent_left) {
        ng->opponent_left = true;
        printf("\nLost the connection to your opponent. Press Enter to continue.\n");
        fflush(stdout);
    }
    pthread_mutex_unlock(&ng->lock);
    return NULL;
}

/* handles one line typed by this player (call while holding the lock) */
static void handle_typed_line(NetGame *ng, const char *line)
{
    if (ng->game.current != ng->me) {
        printf("It's not your turn yet. Waiting for Player %c...\n", ng->game.current);
        return;
    }

    Move m;
    if (!input_parse_move(line, &m)) {
        printf("Please enter exactly four numbers, e.g. 0 0 0 1\n");
        print_turn(ng);
        return;
    }
    MoveError err = board_check_move(&ng->game.board, &m);
    if (err != MOVE_OK) {
        printf("%s\n", board_move_error_message(err));
        print_turn(ng);
        return;
    }

    /* tell the opponent first, then apply the move here */
    char msg[MSG_SIZE];
    snprintf(msg, sizeof msg, "MOVE %d %d %d %d\n", m.r1, m.c1, m.r2, m.c2);
    if (!net_send_line(ng->sock, msg)) {
        ng->opponent_left = true;
        ng->sent_bye = true;
        printf("Lost the connection to your opponent.\n");
        return;
    }

    int completed = game_apply_move(&ng->game, m);
    print_after_move(ng, ng->me, completed);
}

bool netgame_play(bool host)
{
    NetGame ng;
    bool keyboard_open = true;

    /* 1. connect the two machines */
    if (host) {
        ng.sock = net_host();
    } else {
        char ip[MSG_SIZE];
        if (!input_read_text("Enter the host's IP address (e.g. 192.168.64.4): ", ip, sizeof ip)) {
            return false;
        }
        ng.sock = net_join(ip);
    }
    if (ng.sock < 0) {
        printf("Could not start the network game.\n");
        return true;
    }

    /* 2. set up the shared state and the lock */
    game_init(&ng.game, false);
    ng.me = host ? 'A' : 'B';
    ng.opponent_left = false;
    ng.sent_bye = false;
    pthread_mutex_init(&ng.lock, NULL);

    printf("Connected! You are Player %c. Player A goes first.\n", ng.me);
    board_print(&ng.game.board);
    print_turn(&ng);

    /* 3. start the receiver thread */
    pthread_t receiver;
    if (pthread_create(&receiver, NULL, receive_moves, &ng) != 0) {
        perror("pthread_create failed");
        close(ng.sock);
        pthread_mutex_destroy(&ng.lock);
        return true;
    }

    /* 4. main thread: read this player's keyboard until the game ends */
    char line[128];
    while (true) {
        if (!input_read_text(NULL, line, sizeof line)) {
            keyboard_open = false;   /* Ctrl+D */
            break;
        }

        pthread_mutex_lock(&ng.lock);
        bool finished = game_is_over(&ng.game) || ng.opponent_left;
        if (!finished) {
            handle_typed_line(&ng, line);
            finished = game_is_over(&ng.game) || ng.opponent_left;
        }
        fflush(stdout);
        pthread_mutex_unlock(&ng.lock);

        if (finished) {
            break;
        }
    }

    /* 5. say goodbye, wait for the receiver thread, clean up */
    pthread_mutex_lock(&ng.lock);
    say_bye(&ng);
    pthread_mutex_unlock(&ng.lock);

    pthread_join(receiver, NULL);
    close(ng.sock);
    pthread_mutex_destroy(&ng.lock);
    return keyboard_open;
}
