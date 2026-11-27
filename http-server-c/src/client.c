#include <arpa/inet.h>
#include <errno.h>
#include <netdb.h>
#include <signal.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#define MAXBUF 1024
#define PORT "8080"

void *get_addr_in(struct sockaddr *sa) {
  if (sa->sa_family == AF_INET) {
    return &(((struct sockaddr_in *)sa)->sin_addr);
  } else {
    return &(((struct sockaddr_in6 *)sa)->sin6_addr);
  }
}

int main(int argc, char *argv[]) {

  if (argc < 2) {
    fprintf(stderr, "usage: %s <hostname>\n", argv[0]);
    return EXIT_FAILURE;
  }
  int sockfd, numbytes;
  char buf[MAXBUF];

  struct addrinfo hints, *servinfo, *p;
  char s[INET_ADDRSTRLEN];

  memset(&hints, 0, sizeof(hints));
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_STREAM;

  int rv; // return value placeholder for generic function calls (like
          // getaddrinfo)

  // argv[1] = host
  // argv[2] can be 'PORT'
  if ((rv = getaddrinfo(argv[1], PORT, &hints, &servinfo)) == -1) {
    perror("getaddrinfo");
    return EXIT_FAILURE;
  }

  for (p = servinfo; p != NULL; p = p->ai_next) {
    if ((sockfd = socket(p->ai_family, p->ai_socktype, p->ai_protocol)) == -1) {
      perror("client: socket");
      continue;
    }

    inet_ntop(p->ai_family, get_addr_in((struct sockaddr *)p->ai_addr), s,
              sizeof(s));

    printf("client: attempting connection to %s\n", s);

    if (connect(sockfd, p->ai_addr, p->ai_addrlen) == -1) {
      perror("client: connect");
      close(sockfd);
      continue;
    }

    break;
  }

  if (p == NULL) {
    printf("failed to connect");
    return 2;
  }

  printf("client: connected to %s\n", s);

  freeaddrinfo(servinfo);

  if ((numbytes = recv(sockfd, buf, MAXBUF - 1, 0)) == -1) {
    perror("client: recv");
    return EXIT_FAILURE;
  }

  buf[numbytes] = '\0';
  printf("client: recieved '%s'\n", buf);

  close(sockfd);
  return 0;
}
