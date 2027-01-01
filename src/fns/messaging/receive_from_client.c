#include "actions.h"
#include "connections.h"
#include "locker.h"
#include "messaging.h"
#include "threading.h"
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* NOT UNIT TESTED */

static int dispatch_to_handlers(int cfd, const char *request, char *buffer) {
  if (strcmp(request, "unsubscribe") == 0) {
    return unsubscribe(buffer);
  } else if (strcmp(request, "from") == 0) {
    return handle_from(cfd, buffer);
  } else if (strcmp(request, "all") == 0) {
    return handle_all(cfd);
  } else if (strcmp(request, "send") == 0) {
    return handle_send(cfd, buffer);
  }
  fprintf(stderr, "Incorrect request format on socket %d: %s\n", cfd, request);
  return EXIT_FAILURE;
}

int receive_from_client(ArgData *data) {
  char buffer[MAXMSGLEN] = {0};
  char req[20] = {0};

  pthread_mutex_lock(&lock_global);

  fprintf(stderr, "locks\n");
  int status = read_from(data->cfd, buffer, 4);

  if (status == EXIT_FAILURE) {
    perror("read_from @1 receive_from_client");
    pthread_mutex_unlock(&lock_global);
    fprintf(stderr, "unlocks\n");
    return EXIT_FAILURE;
  }
  // NOT AN ERROR
  if (status == 404) {
    pthread_mutex_unlock(&lock_global);
    fprintf(stderr, "Severed connection, unsubscribing...");
    handle_unsubscribe(data->cfd);
    return EXIT_SUCCESS;
  }

  if (strlen(buffer) != 4) {
    fprintf(stderr, "Empty request, terminating...");
    pthread_mutex_unlock(&lock_global);
    epoll_ctl(data->epollfd, EPOLL_CTL_ADD, data->cfd, &data->ev);
    fprintf(stderr, "unlocks\n");
    return EXIT_FAILURE;
  }

  // fprintf(stderr, "buffer: %s\n", buffer);
  long length = strtol(buffer, NULL, 10);
  fprintf(stderr, "length: %ld\n", length);
  // memset(buffer, 0, MAXMSGLEN);
  if (length <= 0 || length > MAXMSGLEN) {
    fprintf(stderr, "Length: %ld", length);
    if (length <= 0) {
      perror("length @1 receive_from_client");
      pthread_mutex_unlock(&lock_global);
      fprintf(stderr, "unlocks\n");
      return EXIT_FAILURE;
    }
    for (; length > MAXMSGLEN; length -= MAXMSGLEN)
      read_from(data->cfd, buffer, MAXMSGLEN);
    read_from(data->cfd, buffer, length);
    pthread_mutex_unlock(&lock_global);
    fprintf(stderr, "unlocks\n");
    perror("length @2 receive_from_client");
  }
  char *buffer_position = &buffer[4];
  fprintf(stderr, "before reading @2");
  if (read_from(data->cfd, buffer_position, length) != EXIT_SUCCESS) {
    perror("read_from @2 receive_from_client");
    fprintf(stderr, "errno: %d", errno);
    pthread_mutex_unlock(&lock_global);
    fprintf(stderr, "unlocks\n");
    return EXIT_FAILURE;
  }
  // fprintf(stderr, "buffer: %s\n", buffer_position);
  pthread_mutex_unlock(&lock_global);
  fprintf(stderr, "unlocks\n");

  epoll_ctl(data->epollfd, EPOLL_CTL_ADD, data->cfd, &data->ev);

  char lenstr[5] = {0};
  memcpy(lenstr, buffer_position, 4 * sizeof(char));
  length = strtol(lenstr, NULL, 10);
  buffer_position += 4;
  fprintf(stderr, "length of request: %ld\n", length);

  memcpy(req, buffer_position, length);
  fprintf(stderr, "rfc -> bp: %s\n", buffer_position);
  fprintf(stderr, "rfc -> bp+l: %s\n", buffer_position + length);

  fflush(stderr);
  return dispatch_to_handlers(data->cfd, req, buffer_position + length);
}
