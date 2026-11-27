#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "example_soem/motor_layer.h"
#include "example_soem/net_compat.h"

#define SERVER_PORT 5000
#define MAX_PACKET_SIZE 512
#define MAX_MOTORS 8

static void print_status(bool ok, const char *msg) {
  if (ok) {
    printf("\033[32m[OK]\033[0m %s\n", msg);
  } else {
    printf("\033[31m[FAIL]\033[0m %s\n", msg);
  }
}

#pragma pack(push, 1)
typedef struct {
  uint32_t can_id;
  uint8_t flags;
  uint8_t len;
  uint8_t data[8];
} RawMotorFrame;
#pragma pack(pop)

static void print_motor_frame(const uint8_t *raw, const RawMotorFrame *frame) {
  printf("motor id=%u flags=0x%02X len=%u raw=", (unsigned)frame->can_id,
         (unsigned)frame->flags, (unsigned)frame->len);
  for (size_t i = 0; i < sizeof(*frame); ++i) {
    printf("%02X ", raw[i]);
  }
  printf("data=");
  if (frame->len > sizeof(frame->data)) {
    printf("invalid length\n");
    return;
  }
  for (uint8_t i = 0; i < frame->len; ++i) {
    printf("%02X ", frame->data[i]);
  }
  printf("\n");
}

static size_t parse_motor_batch(const uint8_t *buf, size_t len,
                                RawMotorFrame *frames, size_t max_frames) {
  size_t out = 0;
  size_t offset = 0;

  while (offset + sizeof(RawMotorFrame) <= len && out < max_frames) {
    RawMotorFrame frame = {0};
    uint8_t *frame_bytes = (uint8_t *)&frame;
    for (size_t i = 0; i < sizeof(frame); ++i) {
      frame_bytes[i] = buf[offset + i];
    }
    frames[out++] = frame;
    offset += sizeof(RawMotorFrame);
  }

  return out;
}

int main(int argc, char **argv) {
  const char *bind_ip = (argc > 1) ? argv[1] : "0.0.0.0";
  encos_socket_t sock;

  if (!encos_net_startup()) {
    encos_socket_error("network startup");
    return 1;
  }

  sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (sock == ENCOS_INVALID_SOCKET) {
    encos_socket_error("socket");
    print_status(false, "UDP socket create failed");
    encos_net_cleanup();
    return 1;
  }

  {
    int opt = 1;
    if (setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, (const char *)&opt,
                   sizeof(opt)) < 0) {
      encos_socket_error("setsockopt");
      encos_close_socket(sock);
      encos_net_cleanup();
      print_status(false, "UDP socket set SO_REUSEADDR failed");
      return 1;
    }
  }

  struct sockaddr_in addr = {0};
  addr.sin_family = AF_INET;
  if (inet_pton(AF_INET, bind_ip, &addr.sin_addr) != 1) {
    fprintf(stderr, "Invalid IP address: %s\n", bind_ip);
    encos_close_socket(sock);
    encos_net_cleanup();
    print_status(false, "Invalid UDP bind IP");
    return 1;
  }
  addr.sin_port = htons(SERVER_PORT);

  if (bind(sock, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
    encos_socket_error("bind");
    encos_close_socket(sock);
    encos_net_cleanup();
    print_status(false, "UDP bind failed");
    return 1;
  }

  print_status(true, "UDP receiver ready");
  printf("UDP 8-motor receive server listening on %s:%d\n", bind_ip,
         SERVER_PORT);

  while (1) {
    uint8_t raw[MAX_PACKET_SIZE] = {0};
    struct sockaddr_in client_addr;
    encos_socklen_t client_len = sizeof(client_addr);
    encos_ssize_t n = recvfrom(sock, (char *)raw, sizeof(raw), 0,
                               (struct sockaddr *)&client_addr, &client_len);
    if (n <= 0) {
      continue;
    }

    char ipbuf[INET_ADDRSTRLEN] = {0};
    inet_ntop(AF_INET, &client_addr.sin_addr, ipbuf, sizeof(ipbuf));

    RawMotorFrame frames[MAX_MOTORS] = {0};
    size_t count = parse_motor_batch(raw, (size_t)n, frames, MAX_MOTORS);

    printf("\033[32m[OK]\033[0m UDP packet from %s:%d => %zu frame(s), %lld "
           "bytes\n",
           ipbuf, ntohs(client_addr.sin_port), count, (long long)n);
    for (size_t i = 0; i < count; ++i) {
      print_motor_frame(raw + i * sizeof(RawMotorFrame), &frames[i]);
    }
    fflush(stdout);
  }

  encos_close_socket(sock);
  encos_net_cleanup();
  return 0;
}
