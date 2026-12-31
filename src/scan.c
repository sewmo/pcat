#include <asm-generic/errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <unistd.h>
#include <netdb.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/epoll.h>
#include <sys/time.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <fcntl.h>
#include <errno.h>
#include <time.h>
#include "../include/types.h"
#include "../include/scan.h"

/*
 TODO: Open <n> sockets, add them to pollfd array, start non-blocking connect, after limit is reached, poll. For each ready socket, determine result and close.
 TODO: Use epoll() for the system described above, instead of normal poll().
 TODO: Use /etc/services file for associating open ports with services.
*/

void scan_syn(struct pcat_config *config) {
  int sockfd = socket(AF_INET, SOCK_RAW, 0);

}

void scan_udp(struct pcat_config *config) {

}

void scan_tcp(struct pcat_config *config) {
  struct addrinfo hints, *servinfo, *p;
  int rv, port_min, port_max;
  
  printf("pcat: Initiating a TCP scan on address %s\n", config->dest_address);

  if (config->scan_range[0] == 0) {
    port_min = 1;
    port_max = 65535;
  } else {
    // TODO: Bad ranges are accepted.
    char *ptr = strtok(config->scan_range, "-");

    port_min = strtol(ptr, NULL, 10);
    while (ptr != NULL) {
      port_max = strtol(ptr, NULL, 10);
      ptr = strtok(NULL, "-");
    } 
  }

  if (port_max > 65535) port_max = 65535;
  if (port_min < 1)     port_min = 1;

  printf("pcat: Scan range: %d-%d\n", port_min, port_max);

  memset(&hints, 0, sizeof(hints));
  hints.ai_family = AF_UNSPEC;
  hints.ai_protocol = IPPROTO_TCP;

  if ((rv = getaddrinfo(config->dest_address, NULL, &hints, &servinfo)) != 0) {
    fprintf(stderr, "pcat: Failed to resolve address %s\n(%s)\n", config->dest_address, gai_strerror(rv));
    exit(1);
  }

  int n = 0;
  for (p = servinfo; p != NULL; p = p->ai_next) n++;

  struct addrinfo *nodes[n];
  printf("pcat: Found %d nodes for destination address\n", n);

  int i = 0;
  for (p = servinfo; p != NULL; p = p->ai_next) {
    nodes[i] = p;
    i++;
  }

  int amount = port_max - port_min + 1;

  for (int i = 0; i < n; i++) {
    struct timeval start, end, diff;
    struct sockaddr_storage addr;
    memcpy(&addr, nodes[i]->ai_addr, nodes[i]->ai_addrlen);
    bool ipv4 = (addr.ss_family == AF_INET);
    bool ipv6 = (addr.ss_family == AF_INET6);
    if (!ipv4 && !ipv6) {
      fprintf(stderr, "pcat: Failed to recognize node domain\n");
      exit(1);
    }
    
    int cnt = 0;
    int opens = 0;
    int timeout = 1500; // Timeout in milliseconds
    int limit = 1000; // Socket batch limit;
    int pnums[limit];
    struct pollfd pfds[limit];
    for (int i = 0; i < limit; i++) {
      pfds[i].fd = -1;
      pfds[i].events = POLLOUT;
      pfds[i].revents = 0;
    }

    printf("pcat: Starting TCP scan for node %d\n", i);
    gettimeofday(&start, NULL);
    for (int port = port_min; port <= port_max; port++) {
      int sockfd;
      if (ipv4) {
        ((struct sockaddr_in *)&addr)->sin_port = htons(port);
      } else if (ipv6) {
        ((struct sockaddr_in6 *)&addr)->sin6_port = htons(port);
      }

      if (ipv4) {
        sockfd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
      } else if (ipv6) {
        sockfd = socket(AF_INET6, SOCK_STREAM, IPPROTO_TCP);
      }

      if (fcntl(sockfd, F_SETFL, fcntl(sockfd, F_GETFL, 0) | O_NONBLOCK) == -1) {
        fprintf(stderr, "pcat: Failed to set socket to non-blocking, errno = %d\n", errno);
        exit(1);
      }

      errno = 0;
      if (connect(sockfd, (struct sockaddr *)&addr, nodes[i]->ai_addrlen) == 0) {
        opens++;
        printf("pcat: Port %d - Open\n", port);
        close(sockfd);
      } else {
        if (errno != EINPROGRESS) {
          if (config->verbosity >= 1)
            printf("pcat: Port %d - Closed\n", port);
          close(sockfd);
        } else { 
          pnums[cnt] = port;
          pfds[cnt].fd = sockfd;
          cnt++;
        }
      }
      // On the last iteration, or if the count exceeds the limit.
      if (cnt >= limit || port == port_max) {
        int waiting_cnt = cnt;
        int elapsed_sec, elapsed_nsec, elapsed_msec;
        int remaining = timeout;
        cnt = 0;
        struct timespec start_time;
        clock_gettime(CLOCK_MONOTONIC, &start_time);

        // While any sockets are still waiting and there is still time remaining.
        while (waiting_cnt > 0 && remaining > 0) {
          struct timespec current_time;
          clock_gettime(CLOCK_MONOTONIC, &current_time);
          elapsed_sec = current_time.tv_sec - start_time.tv_sec;
          elapsed_nsec = current_time.tv_nsec - start_time.tv_nsec;
          elapsed_msec = elapsed_sec * 1000 + elapsed_nsec / 1000000;
          remaining = timeout - elapsed_msec;

          if (remaining <= 0) break;

          if (poll(pfds, limit, remaining) < 0) {
            fprintf(stderr, "pcat: Polling failed unexpectedly!\n");
            perror("(poll)");
            exit(1);
          }

          for (int i = 0; i < limit; i++) {
            if (pfds[i].fd == -1) continue;

            if (pfds[i].revents & POLLOUT) {
              int err;
              socklen_t len = sizeof(err);
              getsockopt(pfds[i].fd, SOL_SOCKET, SO_ERROR, &err, &len);
              if (err == 0) {
                // Check the two ends of the connection.
                // If address and port match, it's the same socket.
                // TODO: Wrap this whole nested block check into a helper function.
                bool match = false;
                struct sockaddr_storage sockaddr, peeraddr;
                socklen_t sockaddrlen = sizeof(sockaddr);
                socklen_t peeraddrlen = sizeof(peeraddr);
                getsockname(pfds[i].fd, (struct sockaddr *)&sockaddr, &sockaddrlen);
                getpeername(pfds[i].fd, (struct sockaddr *)&peeraddr, &peeraddrlen);
                if (sockaddr.ss_family == AF_INET) {
                  struct sockaddr_in *sockin = (struct sockaddr_in *)&sockaddr;
                  struct sockaddr_in *peerin = (struct sockaddr_in *)&peeraddr;
                  if (sockin->sin_addr.s_addr == peerin->sin_addr.s_addr && sockin->sin_port == peerin->sin_port) 
                    match = true;
                } else if (sockaddr.ss_family == AF_INET6) {
                  struct sockaddr_in6 *sockin = (struct sockaddr_in6 *)&sockaddr;
                  struct sockaddr_in6 *peerin = (struct sockaddr_in6 *)&peeraddr;
                  if (memcmp(&sockin->sin6_addr, &peerin->sin6_addr, sizeof(sockin->sin6_addr)) == 0 && sockin->sin6_port == peerin->sin6_port) 
                    match = true;
                }

                if (!match) {
                  opens++;
                  printf("pcat: Port %d - Open (Async success)\n", pnums[i]);
                } else {
                  if (config->verbosity >= 1)
                    printf("pcat: Port %d - Closed\n", pnums[i]);
                }
              } else {
                if (config->verbosity >= 1)
                  printf("pcat: Port %d - Closed (%s)\n", pnums[i], strerror(err));
              }
              waiting_cnt--;
              close(pfds[i].fd);
              pfds[i].fd = -1;
              pfds[i].revents = 0;
            }

          }
        }
        // Cleanup, closes sockets that didn't answer in the remaining time.
        for (int i = 0; i < limit; i++) {
          if (pfds[i].fd != -1) {
            if (config->verbosity >= 1)
              printf("pcat: Port %d - Closed (Filtered)\n", pnums[i]);

            close(pfds[i].fd);
            pfds[i].fd = -1;
            pfds[i].revents = 0;
          }
        }
      }
    }
    gettimeofday(&end, NULL);
    timersub(&end, &start, &diff);
    printf("pcat: %d Open ports - %d Closed ports\n", opens, amount-opens);
    printf("pcat: Elapsed time: %lds, %ldms\n", (long)diff.tv_sec, (long)diff.tv_usec/1000); 

  }
  freeaddrinfo(servinfo);
}
