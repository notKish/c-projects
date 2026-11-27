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
#define PORT "8080"
#define BACKLOG 10

void sigchld_handler(int s) {
  (void)s;
  int saved_errno = errno;
  while (waitpid(-1, NULL, WNOHANG) > 0)
    ;
  errno = saved_errno;
}

void *get_in_addr(struct sockaddr *sa) {
  if (sa->sa_family == AF_INET) {
    return &(((struct sockaddr_in *)sa)->sin_addr);
  }
  return &(((struct sockaddr_in6 *)sa)->sin6_addr);
}

int main(void) {
  // FIX 1: Use NULL for host with AI_PASSIVE (bind to all interfaces)
  const char *host = NULL; // Was "localhost" - this was causing issues
  const char *port = PORT;

  struct addrinfo hints, *result, *p;
  memset(&hints, 0, sizeof(hints));
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_STREAM;
  hints.ai_flags = AI_PASSIVE; // Use with NULL host

  int sockfd = -1, new_fd, yes = 1;
  struct sockaddr_storage their_addr;
  socklen_t sin_size;
  struct sigaction sa;
  char s[INET_ADDRSTRLEN];

  if (getaddrinfo(host, port, &hints, &result) != 0) {
    perror("getaddrinfo");
    return EXIT_FAILURE;
  }

  for (p = result; p != NULL; p = p->ai_next) {
    sockfd = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
    if (sockfd == -1) {
      perror("socket");
      continue;
    }

    if (setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(int)) != 0) {
      perror("setsockopt");
      close(sockfd);
      return EXIT_FAILURE;
    }

    if (bind(sockfd, p->ai_addr, p->ai_addrlen) != 0) {
      perror("bind");
      close(sockfd);
      continue;
    }
    break;
  }

  freeaddrinfo(result);

  if (sockfd == -1) {
    fprintf(stderr, "Failed to bind\n");
    return EXIT_FAILURE;
  }

  if (listen(sockfd, BACKLOG) != 0) {
    perror("listen");
    return EXIT_FAILURE;
  }

  sa.sa_handler = sigchld_handler;
  sigemptyset(&sa.sa_mask);
  sa.sa_flags = SA_RESTART;
  sigaction(SIGCHLD, &sa, NULL);

  printf("Waiting for connections on port %s...\n", PORT);
  fflush(stdout); // FIX 2: Force output to appear immediately

  while (1) {
    sin_size = sizeof(their_addr);
    new_fd = accept(sockfd, (struct sockaddr *)&their_addr, &sin_size);
    if (new_fd == -1) {
      perror("accept");
      continue;
    }

    inet_ntop(their_addr.ss_family, get_in_addr((struct sockaddr *)&their_addr),
              s, sizeof(s));
    printf("server: got connection from %s\n", s);
    fflush(stdout);

    if (!fork()) {
      close(sockfd);
      if (send(new_fd, "Hello, world!", 13, 0) == -1)
        perror("send");
      close(new_fd);
      exit(0);
    }
    close(new_fd);
  }

  return EXIT_SUCCESS;
}
