#ifndef IO_MULTIPLEXING_H
#define IO_MULTIPLEXING_H

#include "pool.h"

int init_network_sockets(int *tcp_fd, int *udp_fd);
int init_poll_loop(int tcp_fd, int udp_fd);
void set_pool_and_tbf(pool_t *pool, int tbf_id);

#endif