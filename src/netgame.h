#ifndef NETGAME_H
#define NETGAME_H

#include <stdbool.h>

/* plays one two-player game over the network
   host = true:  this machine waits for the other player and is Player A
   host = false: this machine asks for the host's IP, connects and is Player B
   returns false only if the keyboard input ended (Ctrl+D) */
bool netgame_play(bool host);

#endif
