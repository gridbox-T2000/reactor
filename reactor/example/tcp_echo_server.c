// gcc -g tcp_echo_server.c -L./.. -lreactor -o echo_server
// export LD_LIBRARY_PATH=../

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <errno.h>

#include <netdb.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/socket.h>

#include "reactor.h"
#include "list.h"   /* container_of */


#define NAME_LEN            32
#define MAX_MSG_LEN         1024
#define REASON_LEN          64
#define KEEPAVLE_MSECONDS   9000

typedef struct server_state_t {
    int             fd;
    int             num;
    int             error;
    cb_args_st      cb_arg;
    char            name[NAME_LEN];
} server_state_st;

typedef struct client_state_t {
    int             fd;
    char            msg_buf[MAX_MSG_LEN];
    int             msg_buflen;
    int             msg_size;
    int             keepalive_timer;;
    server_state_st *server;
    cb_args_st      cb_arg;
    char            name[NAME_LEN];
    char            reason[REASON_LEN];
} client_state_st;


static void running_info_dump(server_state_st *state)
{
    char    buf[4096] = {0};
    int     len = 0;

    len = snprintf(buf, sizeof(buf) - len, "Sever state:\n  client #: %d\n  error: %d\n",
            state->num, state->error);
    reactor_running_state_get(REACTOR_STATE_ALL, buf + len, sizeof(buf) - len);
    printf("%s\n", buf);
    fflush(NULL);
}

static void signal_cb(int signum, cb_args_st *cb_args)
{
    switch (signum) {
    case SIGUSR1:
        server_state_st     *state = container_of(cb_args, server_state_st, cb_arg);
        printf("Signal %d caught, dump debug info.\n", signum);
        running_info_dump(state);
        break;
    case SIGTERM:
        printf("Signal %d caught, terminate.\n", signum);
        reactor_stop();
        break;
    default:
        printf("Signal %d caught, system default action.\n", signum);
    }
}

static int signals_install(server_state_st *state)
{
    int     err;

    err = reactor_signal_add(SIGUSR1, signal_cb, &state->cb_arg);
    if (err) {
        goto out;
    }

    err = reactor_signal_add(SIGTERM, signal_cb, NULL);
    if (err) {
        reactor_signal_remove(SIGUSR1);
        goto out;
    }

out:
    return err;
}

static void signals_uninstall(void)
{
    reactor_signal_remove(SIGUSR1);
    reactor_signal_remove(SIGTERM);
}

static int server_create(uint32_t ipaddr, uint16_t port)
{
    const int           backlog = 5;
    int                 sockfd;
    struct sockaddr_in  saddr;
    int                 err;

    sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd == -1) {
        printf("Failed to create sockfd: %s\n", strerror(errno));
    }

    memset(&saddr, 0, sizeof(saddr));

    saddr.sin_family = AF_INET;
    saddr.sin_addr.s_addr = htonl(ipaddr);
    saddr.sin_port = htons(port);

    err = bind(sockfd, (struct sockaddr*)&saddr, sizeof(saddr));
    if (err) {
        printf("Failed to bind sockfd(%d): %s\n", sockfd, strerror(errno));
        goto out;
    }

    err = listen(sockfd, backlog);
    if (err) {
        printf("Failed to listen sockfd(%d): %s\n", sockfd, strerror(errno));
        goto out;
    }

    printf("Create sockfd(%d) to listen to %x:%d\n", sockfd, ipaddr, port);

out:
    return sockfd;
}

static int safe_recv(int fd, char *buf, int buflen, int *rcvdsz)
{
    int     total = 0;
    int     n;
    int     err = 0;

    while (total < buflen) {
        n = recv(fd, buf + total, buflen - total, MSG_DONTWAIT);
        if (n > 0) {
            total += n;
            continue;
        } else if (n == 0) {
            err = 1;
            break;
        }
        /* Below implies error cases */

        if (errno == EINTR) {
            continue;
        }

        if (errno != EAGAIN && errno != EWOULDBLOCK) {
            err = -1;
        }
        break;
    }

    *rcvdsz = total;

    return err;
}

static int safe_send(int fd, char *buf, int buflen, int *sentsz)
{
    int     total = 0;
    int     n;
    int     err = 0;

    while (total < buflen) {
        n = send(fd, buf + total, buflen - total, MSG_DONTWAIT);
        if (n > 0) {
            total += n;
            continue;
        } else if (n == 0) {
            err = 1;
            break;
        }
        /* Below implies error cases */

        if (errno == EINTR) {
            continue;
        }

        if (errno != EAGAIN && errno != EWOULDBLOCK) {
            err = -1;
        }
        break;
    }

    *sentsz = total;

    return err;
}

static client_state_st* client_alloc(void)
{
    client_state_st     *client;

    client = malloc(sizeof(client_state_st));
    if (client == NULL) {
        goto out;
    }

    memset(client, 0, sizeof(client_state_st));
    client->fd = -1;
    client->msg_buflen = MAX_MSG_LEN;
    client->msg_size = 0;
    client->keepalive_timer = -1;
    client->server = NULL;
    client->cb_arg.name = client->name;

out:
    return client;
}

static void client_destroy(client_state_st *client)
{
    if (client->fd >= 0) {
        reactor_reader_remove(client->fd);
        reactor_writer_remove(client->fd);
        close(client->fd);
    }

    if (client->keepalive_timer >= 0) {
        reactor_timer_remove(client->keepalive_timer);
    }

    client->server->num--;

    printf("Destroy %s for %s, left: %d\n",
           client->name, client->reason, client->server->num);

    free(client);
}

static void client_destroy_cb(int unused, cb_args_st *cb_args)
{
    client_state_st     *cs = container_of(cb_args, client_state_st, cb_arg);

    client_destroy(cs);
}

static void client_die(int timerid, cb_args_st *cb_args)
{
    client_state_st     *cs = container_of(cb_args, client_state_st, cb_arg);

    strncpy(cs->reason, "keepalive timeout", REASON_LEN);
    client_destroy(cs);
}

static void client_reply(int fd, cb_args_st *cb_args)
{
    client_state_st     *cs = container_of(cb_args, client_state_st, cb_arg);
    int                 outsize = 0;
    int                 err;

    if (cs->msg_size > 0) {
        err = safe_send(fd, cs->msg_buf, cs->msg_size, &outsize);
        if (err) {
            printf("Failed to write to handler(%d) to reply %s\n", fd, cs->name);
            strncpy(cs->reason, "peer closed", REASON_LEN);
            reactor_callback_add(client_destroy_cb, cb_args);
        } else {
            printf("Sent %d bytes to %s\n", outsize, cs->name);
        }
        cs->msg_size -= outsize;
    }


    if (cs->msg_size <= 0) {
        err = reactor_writer_remove(fd);
        if (err) {
            printf("Failed to add write handler(%d) for %s: %s\n", fd, cs->name, strerror(-err));
        }
    }
}

static void client_request_handler(int fd, cb_args_st *cb_args)
{
    client_state_st     *cs = container_of(cb_args, client_state_st, cb_arg);
    int                 timer_id;
    int                 outsize = 0;
    int                 err;

    if (cs->keepalive_timer >= 0) {
        reactor_timer_remove(cs->keepalive_timer);
    }

    timer_id = reactor_timer_add(KEEPAVLE_MSECONDS, KEEPAVLE_MSECONDS, client_die, &cs->cb_arg);
    if (timer_id >= 0) {
        cs->keepalive_timer = timer_id;
    } else {
        printf("Failed to add keepalive timer for %s: %s\n", cs->name, strerror(-timer_id));
    }

    err = safe_recv(fd, cs->msg_buf, cs->msg_buflen, &outsize);
    if (err) {
        printf("Failed to read from handler(%d) from %s\n", fd, cs->name);
        strncpy(cs->reason, "peer shutdown", REASON_LEN);
        reactor_callback_add(client_destroy_cb, cb_args);
        return;
    }

    cs->msg_size = outsize;
    if (outsize > 0) {
        err = reactor_writer_add(fd, client_reply, cb_args);
        if (err) {
            printf("Failed to add write handler(%d) for %s: %s\n", fd, cs->name, strerror(-err));
        } else {
            printf("Received %d bytes from %s\n", outsize, cs->name);
        }
    }
}

static void server_handler(int listen_fd, cb_args_st *cb_args)
{
    server_state_st     *ss = container_of(cb_args, server_state_st, cb_arg);
    client_state_st     *client;
    struct sockaddr_in  client_addr;
    socklen_t           addrlen  = sizeof(client_addr);
    int                 connfd;
    char                buf[INET_ADDRSTRLEN] = {0};
    int                 timer_id;
    int                 added = 0;
    int                 err;

    connfd = accept(listen_fd, (struct sockaddr*)&client_addr, &addrlen);
    if (connfd < 0) {
        printf("Failed to accept new connection: %s\n", strerror(errno));
        goto error;
    }

    if (inet_ntop(AF_INET, &client_addr.sin_addr, buf, sizeof(buf)) == NULL) {
        printf("Failed to convert IP address to text: %s\n", strerror(errno));
        goto error;
    }

    client = client_alloc();
    if (client == NULL) {
        printf("Failed to allocate memory fo new client\n");
        goto error;
    }

    client->fd = connfd;
    client->server = ss;
    snprintf(client->name, NAME_LEN, "client-%s:%d", buf, ntohs(client_addr.sin_port));

    err = reactor_reader_add(connfd, client_request_handler, &client->cb_arg);
    if (err) {
        printf("Failed to add read handler(%d) for %s: %s\n", connfd, client->name, strerror(-err));
        goto error;
    } else {
        added = 1;
    }

    timer_id = reactor_timer_add(KEEPAVLE_MSECONDS, KEEPAVLE_MSECONDS, client_die, &client->cb_arg);
    if (timer_id < 0) {
        printf("Failed to add keepalive timer for %s: %s\n", client->name, strerror(-timer_id));
        goto error;
    }

    client->keepalive_timer = timer_id;
    ss->num++;

    printf("Accept a new %s, total %d\n", client->name, ss->num);
    return;

error:
    if (added) {
        reactor_reader_remove(connfd);
    }

    if (client != NULL) {
        free(client);
    }

    if (connfd >= 0) {
        close(connfd);
    }

    ss->error++;
}

int main(int argc, char *argv[])
{
    int             err;
    int             server_fd;
    server_state_st server_state = {.name = 0, .error = 0, .name = "listen_fd"};
    int             server_sock;

    err = reactor_init_default();
    if (err) {
        goto out;
    }

    err = signals_install(&server_state);
    if (err) {
        goto out;
    }

    server_sock = server_create(INADDR_LOOPBACK, 6666);
    if (server_sock == -1) {
        goto out;
    }

    server_state.fd = server_sock;
    server_state.cb_arg.name = server_state.name;
    err = reactor_reader_add(server_sock, server_handler, &server_state.cb_arg);
    if (err) {
        goto out;
    }

    reactor_event_loop();

    reactor_reader_remove(server_sock);
    close(server_sock);

    signals_uninstall();

out:
    reactor_deinit();

    return err;
}

