#include <errno.h>
#include <stdio.h>
#include <netdb.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/types.h>

#define PORT "12000"


int prepare_socket(int* sockfd) {
  struct addrinfo hints, *info;

  memset(&hints, 0, sizeof hints);
  hints.ai_family = AF_UNSPEC;
  hints.ai_socktype = SOCK_STREAM;
  hints.ai_flags = AI_PASSIVE;

  // get the addrinfo of the port that i want to listen on
  int status;
  if((status = getaddrinfo(NULL, PORT, &hints, &info)) != 0) {
    fprintf(stderr, "getaddrinfo: %s\n", gai_strerror(status));
    return 1;
  }

  // create and bind the socket to that port
  *sockfd = socket(info->ai_family, info->ai_socktype, info->ai_protocol);

  int yes = 1;
  setsockopt(*sockfd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);

  if(*sockfd == -1) {
    freeaddrinfo(info);
    fprintf(stderr, "socket: %s", strerror(errno));
    return 1;
  }
  if((status = bind(*sockfd, info->ai_addr, info->ai_addrlen)) != 0) {
    freeaddrinfo(info);
    fprintf(stderr, "bind: %s\n", strerror(errno));
    return 1;
  }
  freeaddrinfo(info);
  return 0;
}

int listen_and_accept(int* sockfd) {
  struct sockaddr_storage their_addr;
  socklen_t addr_size = sizeof their_addr;
  listen(*sockfd, 3);
  printf("Listening on port %s...\n", PORT);
  return accept(*sockfd, (struct sockaddr*)&their_addr, &addr_size);
}

int receive(int* sockfd, char* buffer) {
  int status;
  if((status = recv(*sockfd, buffer, 4096, 0)) < 0)  {
    fprintf(stderr, "recv: %s\n", strerror(errno));
    return -1;
  }
  return status;
}

int parse_request(char* req, char* parsed) {
  for(int i = 0; i < 4091; ++i) {
    if(strncmp(req + i, "\r\n\r\n", 4) == 0) {
      if(strlen(req) - i > 512) {
        fprintf(stderr, "The copied text doesn't fit inside the buffer");
      }
      strcpy(parsed, req + i + 4);
      return 0;
    }
  }
  return -1;
} 

int main(void) {
  int socketfd;
  if(prepare_socket(&socketfd) != 0) {
    return 1;
  }
  for(;;) {
    int conn_socket = listen_and_accept(&socketfd);
    char buffer[4096] = {0};
    char parsed[512] = {0};
    int total_received = 0;
    for(;;) {
      int received_now = receive(&conn_socket, buffer + total_received);
      if(received_now == -1 || received_now == 0) {
        return 1;
      }
      total_received += received_now;
      if(strstr(buffer, "\r\n\r\n") != NULL) break;
    }
    printf("buffer contents:\n %s", buffer);
    if(parse_request(buffer, parsed) != 0) {
      fprintf(stderr, "parse_request: parsing failed\n");
    } else {
      printf("parsed message contents:\n %s", parsed);
    }
    close(conn_socket);
  }
  close(socketfd);
  return 0;
}

