#ifndef _MSG_PROTOCOLS_H_
#define _MSG_PROTOCOLS_H_

#include <stddef.h>
#include <sys/epoll.h>

#define MAXMSGLEN 4096

/* Messaging metadata protocol formats, will probably change slightly with time */
#define SUBSCRIBE "%04d%04d%s"
#define UNSUBSCRIBE "%00150011unsubscribe"
#define REQUEST "%04d0004from%d%s"
#define REQUEST_ALL "00070003all"
#define RESPONSE "%04d0012responsefrom%04d%s%04d%s" // from %s to %s
#define ACKNOWLEDGE "%04d0006served%04d%s%04d%s" // to %s payload %s
#define SEND "%04d0004send%d%s%d%s" // to %s payload %s

typedef enum { STRING, MAIL, ACKNOWLEDGEMENT } MessageType;

int read_from(int cfd, char *buffer, size_t n);

int receive_from_client(int *cfd, int epollfd, struct epoll_event *ev);

int send_to_client(int cfd, void *data, size_t n, MessageType type);

#endif
