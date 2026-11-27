#include <arpa/inet.h>
#include <netdb.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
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
  struct addrinfo hints, *servinfo, *p;
  memset(&hints, 0, sizeof(hints));
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_DGRAM;

  if (getaddrinfo(argv[1], PORT, &hints, &servinfo) == -1) {
    perror("client: getaddrinfo");
    return EXIT_FAILURE;
  }

  int sockfd;
  for (p = servinfo; p != NULL; p = p->ai_next) {
    if ((sockfd = socket(p->ai_family, p->ai_socktype, p->ai_protocol)) == -1) {
      perror("client: socket");
      continue;
    }

    break;
  }

  if (p == NULL) {
    perror("client: couldn't connect");
    freeaddrinfo(servinfo);
    return EXIT_FAILURE;
  }

  struct sockaddr *dest_addr = p->ai_addr;
  socklen_t dest_len = p->ai_addrlen;
  int numbytes;
  if ((numbytes = sendto(sockfd, argv[2], strlen(argv[2]), 0, dest_addr,
                         dest_len)) == -1) {
    perror("client: sendto");
    return EXIT_FAILURE;
  }

  printf("client: send %d bytes to %s", numbytes, argv[2]);
  close(sockfd);

  return 0;
}
