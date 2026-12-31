#include <errno.h>
#include <math.h>
#include <netdb.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#define PORT "12000"

int prepare_socket(int *sockfd) {
  struct addrinfo hints, *info;

  memset(&hints, 0, sizeof hints);
  hints.ai_family = AF_UNSPEC;
  hints.ai_socktype = SOCK_STREAM;
  hints.ai_flags = AI_PASSIVE;

  // get the addrinfo of the port that i want to listen on
  int status;
  if ((status = getaddrinfo(NULL, PORT, &hints, &info)) != 0) {
    fprintf(stderr, "getaddrinfo: %s\n", gai_strerror(status));
    return 1;
  }

  // create and bind the socket to that port
  *sockfd = socket(info->ai_family, info->ai_socktype, info->ai_protocol);

  int yes = 1;

  if (*sockfd == -1) {
    freeaddrinfo(info);
    fprintf(stderr, "socket: %s", strerror(errno));
    return 1;
  }
  setsockopt(*sockfd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);
  if ((status = bind(*sockfd, info->ai_addr, info->ai_addrlen)) != 0) {
    freeaddrinfo(info);
    fprintf(stderr, "bind: %s\n", strerror(errno));
    return 1;
  }
  freeaddrinfo(info);
  return 0;
}

int listen_and_accept(int *sockfd) {
  struct sockaddr_storage their_addr;
  socklen_t addr_size = sizeof their_addr;
  listen(*sockfd, 3);
  return accept(*sockfd, (struct sockaddr *)&their_addr, &addr_size);
}

int receive(int *sockfd, char *buffer) {
  int status;
  if ((status = recv(*sockfd, buffer, 4096, 0)) < 0) {
    fprintf(stderr, "recv: %s\n", strerror(errno));
    return -1;
  }
  return status;
}

int parse_content_length(char *req) {
  int content_length = 0;
  char content_length_key_str[100] = {0};
  char content_length_value_str[100] = {0};
  int parsing_content_length_key = 0;
  int parsing_content_length_value = 0;
  for (int i = 0; i < 4095; ++i) {
    if (parsing_content_length_key == 1) {
      if (strlen(content_length_key_str) == 99) {
        fprintf(stderr, "content_length_key_str buffer exceeded\n");
        return -1;
      }
      strncat(content_length_key_str, req + i, 1);
    }
    if (parsing_content_length_value == 1) {
      if (strlen(content_length_value_str) == 99) {
        fprintf(stderr, "content_length_value_str buffer exceeded\n");
        return -1;
      }
      strncat(content_length_value_str, req + i, 1);
    }
    if (strncmp("Content-Length:", content_length_key_str, 15) == 0) {
      parsing_content_length_key = 0;
      parsing_content_length_value = 1;
    }
    if (req[i] == '\n') {
      if (parsing_content_length_value == 1) {
        return atoi(content_length_value_str);
      }
      parsing_content_length_key = 1;
      parsing_content_length_value = 0;
      content_length_key_str[0] = 0;
    }
  }
  return -1;
}

int parse_request(char *req, char *parsed) {
  for (int i = 0; i < 4091; ++i) {
    if (strncmp(req + i, "\r\n\r\n", 4) == 0) {
      if (strlen(req) - i > 512) {
        fprintf(stderr, "The copied text doesn't fit inside the buffer\n");
        return -1;
      }
      strcpy(parsed, req + i + 12);
      parsed[strlen(parsed) - 2] = 0;
      return 0;
    }
  }
  return 1;
}

void send_minimal_response(int *sockfd) {
  const char* response = "HTTP/1.1 200 OK\r\nContent-Length: 0\r\n\r\n";
  if(send(*sockfd, response, strlen(response), 0) == -1) {
    fprintf(stderr, "send: %s\n", strerror(errno));
  }
}

int main(void) {
  int socketfd;
  if (prepare_socket(&socketfd) != 0) {
    return 1;
  }
  for (;;) {
    int conn_socket = listen_and_accept(&socketfd);
    char buffer[4096] = {0};
    char message[512] = {0};
    int total_received = 0;
    int message_received = -1;
    int expected_message_length = -1;
    for (;;) {
      int received_now = receive(&conn_socket, buffer + total_received);
      if (received_now == -1 || received_now == 0) {
        return 1;
      }
      total_received += received_now;
      if (message_received != -1) {
        message_received += received_now;
      }

      if (strstr(buffer, "\r\n\r\n") != NULL && message_received == -1) {
        message_received = buffer + total_received - strstr(buffer, "\r\n\r\n");
        expected_message_length = parse_content_length(buffer);
        if (expected_message_length == -1) {
          return 1;
        }
      };
      if (message_received >= expected_message_length) {
        send_minimal_response(&conn_socket);
        break;
      }
    }
    if (parse_request(buffer, message) != 0) {
      fprintf(stderr, "parse_request: parsing failed\n");
      close(conn_socket);
    } else {
      // piping message into the 'wl-copy' cli command
      FILE* clipboardfd = popen("wl-copy > /dev/null 2>&1", "w");
      close(conn_socket);
      fwrite(message, strlen(message), 1, clipboardfd);
      pclose(clipboardfd);
    }
  }
  close(socketfd);
  return 0;
}
