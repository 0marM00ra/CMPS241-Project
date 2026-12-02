#ifndef NET_H
#define NET_H

#include <stdbool.h>
#include <stddef.h>

/* the TCP port the host listens on */
#define NET_PORT 5555

/* host side: waits for one player to connect on NET_PORT
   returns the connected socket, or -1 if something failed */
int net_host(void);

/* joining side: connects to the host at the given IPv4 address (e.g. "192.168.64.4")
   returns the connected socket, or -1 if the address is wrong or nobody is hosting */
int net_join(const char *ip);

/* sends the whole text over the socket, returns false if the connection is broken */
bool net_send_line(int sock, const char *text);

/* reads one line (up to '\n') from the socket into buf, without the '\n'
   returns false if the other side closed the connection */
bool net_read_line(int sock, char *buf, size_t size);

#endif
