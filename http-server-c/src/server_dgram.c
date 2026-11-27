#include <arpa/inet.h>
#include <netdb.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#define MAXBUF 1024
#define PORT "4950"

void *get_addr_in(struct sockaddr *sa) {
  if (sa->sa_family == AF_INET) {
    return &(((struct sockaddr_in *)sa)->sin_addr);
  } else {
    return &(((struct sockaddr_in6 *)sa)->sin6_addr);
  }
}

int main(int argc, char *argv[]) {
  const char *hostname = NULL;
  const char *port = PORT;

  struct addrinfo hints, *servinfo;
  memset(&hints, 0, sizeof(hints));
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_DGRAM;
  hints.ai_flags = AI_PASSIVE;

  if (getaddrinfo(hostname, port, &hints, &servinfo) == -1) {
    perror("server dgram: getaddrinfo");
    return EXIT_FAILURE;
  }

  struct addrinfo *p;
  int sockfd;
  for (p = servinfo; p != NULL; p = p->ai_next) {
    if ((sockfd = socket(p->ai_family, p->ai_socktype, p->ai_protocol)) == -1) {
      perror("server dgram: socket");
      continue;
    }

    if (bind(sockfd, p->ai_addr, p->ai_addrlen) == -1) {
      close(sockfd);
      perror("server dgram: bind");
      continue;
    }

    break;
  }

  if (p == NULL) {
    perror("server dgram: failed socket connection");
    return EXIT_FAILURE;
  }

  freeaddrinfo(servinfo);

  printf("waiting to recvfrom..\n");

  struct sockaddr_storage their_addr;
  socklen_t addr_len = sizeof their_addr;
  char buf[MAXBUF];
  int numbytes;
  if ((numbytes = recvfrom(sockfd, buf, MAXBUF - 1, 0,
                           (struct sockaddr *)&their_addr, &addr_len)) == -1) {
    perror("server dgram: recvform");
    return EXIT_FAILURE;
  }
  char s[INET_ADDRSTRLEN];
  printf("server: got packet from %s\n",
         inet_ntop(their_addr.ss_family,
                   get_addr_in((struct sockaddr *)&their_addr), s, sizeof(s)));

  printf("server dgram: packet is %d bytes long\n", numbytes);
  buf[numbytes] = '\0';
  printf("server dgram: packet contains \"%s\"\n", buf);
  close(sockfd);
  return EXIT_SUCCESS;
}
