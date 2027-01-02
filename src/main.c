#include "actions.h"
#include "connections.h"
#include "locker.h"
#include "messaging.h"
#include "threading.h"
#include <fcntl.h>
#include <netdb.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/epoll.h>
#include <unistd.h>

#define MAX_EV 64

int main(int argc, char *argv[]) {

  struct epoll_event ev, events[MAX_EV];
  int client_fd, epollfd, nfds;

  epollfd = epoll_create1(0);
  if (epollfd == -1) {
    perror("epoll_create1");
    exit(EXIT_FAILURE);
  }

  ev.events = EPOLLIN;

  if (init_locks() == EXIT_FAILURE) {
    perror("init_locks");
    return EXIT_FAILURE;
  }

  if (argc != 2) {
    printf("Number of threads ommitted, default is 5.\n");
    thread_pool_init(5);
  } else
    thread_pool_init(atoi(argv[1]));

  if (init_server_socket() == EXIT_FAILURE) {
    perror("init_server_socket");
    printf("server failed to initialize!\n");
    exit(EXIT_FAILURE);
  }
  ev.data.fd = server_fd;
  if (epoll_ctl(epollfd, EPOLL_CTL_ADD, server_fd, &ev) == -1) {
    perror("epoll_ctl: server_fd");
    exit(EXIT_FAILURE);
  }

  struct sockaddr_storage client_sockaddr;
  memset(&client_sockaddr, 0, sizeof(client_sockaddr));
  socklen_t addrlen;
  int status = EXIT_SUCCESS;

  for (;;) {
    nfds = epoll_wait(epollfd, events, MAX_EV, -1);
    if (nfds == -1) {
      perror("epoll_wait");
      exit(EXIT_FAILURE);
    }

    for (int i = 0; i < nfds; i++) {
      if (events[i].data.fd == server_fd) { // ON SFD
        addrlen = sizeof(struct sockaddr_in6);
        client_fd =
            accept(server_fd, (struct sockaddr *)&client_sockaddr, &addrlen);
        if (client_fd == -1) {
          perror("accept");
          status = EXIT_FAILURE;
        }
        int flags = fcntl(client_fd, F_GETFL, 0);
        if (flags < 0 || fcntl(client_fd, F_SETFL, flags | O_NONBLOCK) < 0) {
          close(client_fd);
          client_fd = -1;
        }
        char service[NI_MAXSERV];
        int rc = getnameinfo((struct sockaddr *)&client_sockaddr, addrlen, NULL,
                             0, service, sizeof(service), NI_NUMERICSERV);
        if (rc != 0) {
          fprintf(stderr, "getnameinfo: %s\n", gai_strerror(rc));
          exit(EXIT_FAILURE);
        } else {
          char format[512] = {0};
          sprintf(format, SUBSCRIBE, 4 + (int)strlen(service),
                  (int)strlen(service), service);
          send_to_client(client_fd, format, 8 + (int)strlen(service), STRING);
          subscribe(client_fd, service, &client_sockaddr, addrlen);
          fprintf(stderr, "subscribed\n");
          ev.events = EPOLLIN;
          ev.data.fd = client_fd;
          if (epoll_ctl(epollfd, EPOLL_CTL_ADD, client_fd, &ev) == -1) {
            perror("epoll_ctl: client_fd");
            status = EXIT_FAILURE;
          }
        }
      } else if (events[i].events & EPOLLRDHUP ||
                 events[i].events & EPOLLHUP) { // CLEANUP
        fprintf(stderr, "Before cleaning the socket %d\n", events[i].data.fd);
        if (epoll_ctl(epollfd, EPOLL_CTL_DEL, events[i].data.fd, NULL) == -1)
          perror("epoll_ctl @ cleanup DEL");
        while (read_from(events[i].data.fd, NULL, 128) != 404)
          ;
        push_task((task)handle_unsubscribe);
        push_arg((ArgData){.cfd = events[i].data.fd});
        pthread_cond_signal(&data_funcs_condition);
      } else { // READY

        static int pass = 1;
        fprintf(stderr, "pass %d\n", pass++);

        fprintf(stderr, "cfd: %d\n", events[i].data.fd);
        fprintf(stderr, "server_fd: %d\n", server_fd);

        if (epoll_ctl(epollfd, EPOLL_CTL_DEL, events[i].data.fd, &ev) == -1)
          perror("epoll_ctl: DEL");
        push_task((task)receive_from_client);
        push_arg(
            (ArgData){.cfd = events[i].data.fd, .epollfd = epollfd, .ev = ev});
        pthread_cond_signal(&data_funcs_condition);
      }
    }
  }

  destroy_locks();

  return EXIT_SUCCESS;
}
