#include "listing.h"
#include "messaging.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>

int send_to_client(int cfd, void *data, size_t n, MessageType type) {
  Mail *mail;
  char *payload;
  switch (type) {

  case STRING:
    send(cfd, data, n, MSG_NOSIGNAL);
    break;

  case MAIL:
    mail = data;
    payload =
        calloc(strlen(mail->from) + strlen(mail->payload) + 32, sizeof(char));
    sprintf(payload, RESPONSE,
            (int)strlen(mail->from) + (int)strlen(mail->payload) + 28,
            (int)strlen(mail->from), mail->from, (int)strlen(mail->payload),
            mail->payload);
    fprintf(stderr, "payload: %s\n", payload);
    send(cfd, payload, strlen(payload), MSG_NOSIGNAL);
    free(payload);
    break;

  case ACKNOWLEDGEMENT:
    mail = data;
    fprintf(stderr, "%s", mail->payload);
    payload =
        calloc(strlen(mail->to) + strlen(mail->payload) + 32, sizeof(char));
    sprintf(payload, ACKNOWLEDGE, 18 + (int)strlen(mail->to) + (int)strlen(mail->payload), (int)strlen(mail->to), mail->to,
            (int)strlen(mail->payload), mail->payload);
    send(cfd, payload, strlen(payload), MSG_NOSIGNAL);
    free(payload);
    break;
  default:
    perror("Entered default state on send to client. Shouldn't happen");
    return EXIT_FAILURE;
  }
  fprintf(stderr, "It reached the end\n");
  return EXIT_SUCCESS;
}
