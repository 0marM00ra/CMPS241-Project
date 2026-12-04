#include "net.h"

#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <ifaddrs.h>

/* prints every IPv4 address of this machine so the other player knows what to type
   (each network card, e.g. Wi-Fi or the VM network, has its own address) */
static void print_my_addresses(void)
{
    struct ifaddrs *list;
    if (getifaddrs(&list) != 0) {
        printf("Find this machine's IP address with the command: ip addr\n");
        return;
    }

    int found = 0;
    for (struct ifaddrs *ifa = list; ifa != NULL; ifa = ifa->ifa_next) {
        if (ifa->ifa_addr == NULL || ifa->ifa_addr->sa_family != AF_INET) {
            continue;   /* only IPv4 */
        }
        struct sockaddr_in *addr = (struct sockaddr_in *)ifa->ifa_addr;
        char ip[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &addr->sin_addr, ip, INET_ADDRSTRLEN);

        /* skip 127.x.x.x (this machine only) and 169.254.x.x (no real network) */
        if (strncmp(ip, "127.", 4) == 0 || strncmp(ip, "169.254.", 8) == 0) {
            continue;
        }
        if (found == 0) {
            printf("Tell the other player to choose 4 and type one of these addresses:\n");
        }
        printf("   %-15s  (%s)\n", ip, ifa->ifa_name);
        found++;
    }
    freeifaddrs(list);

    if (found == 0) {
        printf("No network found. Connect to Wi-Fi or a hotspot first.\n");
    } else if (found > 1) {
        printf("(Use the one on the same network as the other player.)\n");
    }
}

int net_host(void)
{
    struct sockaddr_in address;
    socklen_t addrlen = sizeof(address);

    /* 1. create a TCP socket */
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) {
        perror("socket failed");
        return -1;
    }

    /* 2. bind it to all network interfaces on NET_PORT */
    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(NET_PORT);

    /* right after a game the port can stay busy for up to a minute,
       so keep trying for a while instead of giving up straight away */
    int tries = 0;
    while (bind(server_fd, (struct sockaddr *)&address, sizeof(address)) < 0) {
        tries++;
        if (tries > 40) {
            perror("bind failed");
            close(server_fd);
            return -1;
        }
        printf("Port %d is still busy from the last game, trying again in 2 seconds...\n", NET_PORT);
        fflush(stdout);
        sleep(2);
    }

    /* 3. listen: we only need one other player */
    if (listen(server_fd, 1) < 0) {
        perror("listen failed");
        close(server_fd);
        return -1;
    }

    print_my_addresses();
    printf("Waiting for the other player to join on port %d...\n", NET_PORT);
    fflush(stdout);

    /* 4. accept the other player */
    int client_fd = accept(server_fd, (struct sockaddr *)&address, &addrlen);
    if (client_fd < 0) {
        perror("accept failed");
        close(server_fd);
        return -1;
    }

    char client_ip[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, &address.sin_addr, client_ip, INET_ADDRSTRLEN);
    printf("Player B joined from %s\n", client_ip);

    /* no one else can join, so the listening socket is not needed anymore */
    close(server_fd);
    return client_fd;
}

int net_join(const char *ip)
{
    struct sockaddr_in server;
    memset(&server, 0, sizeof(server));
    server.sin_family = AF_INET;
    server.sin_port = htons(NET_PORT);

    /* turn the text address into binary form; returns 1 if it was valid */
    if (inet_pton(AF_INET, ip, &server.sin_addr) != 1) {
        printf("\"%s\" is not a valid IPv4 address.\n", ip);
        return -1;
    }

    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        perror("socket failed");
        return -1;
    }

    printf("Connecting to %s on port %d...\n", ip, NET_PORT);
    fflush(stdout);
    if (connect(sock, (struct sockaddr *)&server, sizeof(server)) < 0) {
        perror("connect failed");
        close(sock);
        return -1;
    }
    return sock;
}

bool net_send_line(int sock, const char *text)
{
    size_t len = strlen(text);
    size_t sent = 0;

    /* write can send less than we asked, so loop until everything is sent */
    while (sent < len) {
        ssize_t n = write(sock, text + sent, len - sent);
        if (n <= 0) {
            return false;
        }
        sent += (size_t)n;
    }
    return true;
}

bool net_read_line(int sock, char *buf, size_t size)
{
    size_t len = 0;
    char ch;

    /* TCP is a stream, not separate messages, so read one byte
       at a time until the end of the line */
    while (true) {
        ssize_t n = read(sock, &ch, 1);
        if (n <= 0) {
            return false;   /* the other side closed the connection */
        }
        if (ch == '\n') {
            break;
        }
        /* skip '\r' and anything that does not fit in buf */
        if (ch != '\r' && len < size - 1) {
            buf[len++] = ch;
        }
    }
    buf[len] = '\0';
    return true;
}
