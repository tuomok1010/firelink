#include "io_core/io_core.h"
#include "io_core/io_error.h"
#include "test_send_to_recv_from.h"

#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

#define RECEIVING_PORT                                         \
  (65000U) // Port that the receiver is bound to

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <WinSock2.h>
#include <WS2tcpip.h>
#include <Windows.h>

typedef SOCKET FL_Socket;
#define FL_INVALID_SOCKET INVALID_SOCKET

#elif defined(__linux__)
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <sys/socket.h>
#include <netinet/in.h>

typedef int FL_Socket;
#define FL_INVALID_SOCKET (-1)
#endif

#define TEST_ASSERT(condition)                                 \
  do                                                           \
  {                                                            \
    if (!(condition))                                          \
    {                                                          \
      fprintf(stderr, "FAILED: %s (%s:%d)\n", #condition,      \
              __FILE__, __LINE__);                             \
      goto cleanup;                                            \
    }                                                          \
  } while (0)

#ifdef _WIN32
static fl_io_backend_t backend = FL_IO_BACKEND_IOCP;
static FL_Socket OpenReceivingSocket()
{
  SOCKET s = WSASocketW(AF_INET, SOCK_DGRAM, 0, NULL, 0,
                        WSA_FLAG_OVERLAPPED);
  if (s == INVALID_SOCKET)
  {
    DWORD err = WSAGetLastError();
    fprintf(stderr, "WSASocketW() error %lu\n", err);
    return FL_INVALID_SOCKET;
  }

  int opt = 1;
  if (setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &opt,
                 sizeof(opt)) == -1)
  {
    int err = errno;
    fprintf(stderr, "setsockopt error %d\n", err);
    closesocket(s);
    return FL_INVALID_SOCKET;
  }

  struct sockaddr_in addr;
  addr.sin_family = AF_INET;
  addr.sin_port = htons(RECEIVING_PORT);
  addr.sin_addr.S_un.S_addr = htonl(INADDR_ANY);

  if (bind(s, (struct sockaddr*)&addr, sizeof(addr)) != 0)
  {
    DWORD err = WSAGetLastError();
    fprintf(stderr, "bind() error %lu\n", err);
    closesocket(s);
    return FL_INVALID_SOCKET;
  }

  return s;
}

static FL_Socket OpenSendingSocket()
{
  SOCKET s = WSASocketW(AF_INET, SOCK_DGRAM, 0, NULL, 0,
                        WSA_FLAG_OVERLAPPED);
  if (s == INVALID_SOCKET)
  {
    DWORD err = WSAGetLastError();
    fprintf(stderr, "WSASocketW() error %lu\n", err);
    return FL_INVALID_SOCKET;
  }

  return s;
}

static void CloseSocket(FL_Socket s)
{
  closesocket(s);
}

#elif defined(__linux__)
static fl_io_backend_t backend = FL_IO_BACKEND_IO_URING;
static FL_Socket OpenListeningSocket()
{
  int s = socket(AF_INET, SOCK_STREAM, 0);
  if (s == -1)
  {
    int err = errno;
    fprintf(stderr, "socket error %d\n", err);
    return FL_INVALID_SOCKET;
  }

  int opt = 1;
  if (setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &opt,
                 sizeof(opt)) == -1)
  {
    int err = errno;
    fprintf(stderr, "setsockopt error %d\n", err);
    close(s);
    return FL_INVALID_SOCKET;
  }

  struct sockaddr_in addr;
  addr.sin_family = AF_INET;
  addr.sin_port = htons(LISTENING_PORT);
  addr.sin_addr.s_addr = htonl(INADDR_ANY);

  if (bind(s, (struct sockaddr*)&addr, sizeof(addr)) != 0)
  {
    int err = errno;
    fprintf(stderr, "bind() error %d\n", err);
    close(s);
    return FL_INVALID_SOCKET;
  }

  if (listen(s, 5) != 0)
  {
    int err = errno;
    fprintf(stderr, "listen() error %d\n", err);
    close(s);
    return FL_INVALID_SOCKET;
  }

  return s;
}

static FL_Socket OpenConnectingSocket()
{
  int s = socket(AF_INET, SOCK_STREAM, 0);
  if (s == -1)
  {
    int err = errno;
    fprintf(stderr, "socket error %d\n", err);
    return FL_INVALID_SOCKET;
  }

  struct sockaddr_in addr;
  addr.sin_family = AF_INET;
  addr.sin_port = htons(0);
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

  if (bind(s, (struct sockaddr*)&addr, sizeof(addr)) != 0)
  {
    int err = errno;
    fprintf(stderr, "bind() error %d\n", err);
    close(s);
    return FL_INVALID_SOCKET;
  }

  return s;
}

static void CloseSocket(FL_Socket s)
{
  close(s);
}
#endif

int test_send_to_recv_from()
{
  // Initialize return value to 1(Failure)
  int result = 1;

  // Initialize error
  fl_io_error_t err = FL_IO_E_NONE;

  // Socket handles
  FL_Socket receiving_socket = FL_INVALID_SOCKET;
  FL_Socket sending_socket = FL_INVALID_SOCKET;

  // Test user data for the operations
  bool seen[2] = {false, false};
  int user_datas[2] = {1, 2}; // 1 = send_to, 2 = recv_from

  // Operations (must remain valid until IO completion
  fl_io_operation_t ops[2];
  memset(ops, 0, sizeof(ops));

  // Storage for completed operations
  int total_completed = 0;
  fl_io_completion_t completed_ops[2];
  memset(completed_ops, 0, sizeof(completed_ops));

  // IO context
  fl_io_context_t* ctx = NULL;

  // Create IO context
  ctx = io_create(backend);
  TEST_ASSERT(ctx != NULL);

  // Open receiving socket
  receiving_socket = OpenReceivingSocket();
  TEST_ASSERT(receiving_socket != FL_INVALID_SOCKET);

  // Open sending socket
  sending_socket = OpenSendingSocket();
  TEST_ASSERT(sending_socket != FL_INVALID_SOCKET);

  // Associate receiving socket with IO context
  err = io_associate(ctx, (void*)(uintptr_t)receiving_socket);
  TEST_ASSERT(err == FL_IO_E_NONE);

  // Associate sending socket with IO context
  err = io_associate(ctx, (void*)(uintptr_t)sending_socket);
  TEST_ASSERT(err == FL_IO_E_NONE);

  // Buffers for sending and receiving
  char send_buffer[512];
  char recv_buffer[512];
  memset(send_buffer, 0, 512);
  memset(recv_buffer, 0, 512);

  snprintf(send_buffer, sizeof(send_buffer), "test");

  // Create IO operation for send_to
  ops[0].type = FL_IO_OP_SEND_TO;
  ops[0].handle = (void*)(uintptr_t)sending_socket;
  ops[0].user_data = (void*)&user_datas[0];
  ops[0].data.datagram.address.family = FL_IO_AF_INET;
  ops[0].data.datagram.address.port = 65000;
  ops[0].data.datagram.address.ip.ipv4[0] = 127;
  ops[0].data.datagram.address.ip.ipv4[1] = 0;
  ops[0].data.datagram.address.ip.ipv4[2] = 0;
  ops[0].data.datagram.address.ip.ipv4[3] = 1;
  ops[0].data.datagram.buffer = send_buffer;
  ops[0].data.datagram.size = strlen(send_buffer);

  // Create IO operation for recv_from
  ops[1].type = FL_IO_OP_RECV_FROM;
  ops[1].handle = (void*)(uintptr_t)receiving_socket;
  ops[1].user_data = (void*)&user_datas[1];
  ops[1].data.connect.address.family = FL_IO_AF_INET;
  ops[1].data.datagram.buffer = recv_buffer;
  ops[1].data.datagram.size = sizeof(recv_buffer);

  // Submit send to operation
  err = io_submit(ctx, &ops[0]);
  TEST_ASSERT(err == FL_IO_E_NONE);

  // Submit recv from operation
  err = io_submit(ctx, &ops[1]);
  TEST_ASSERT(err == FL_IO_E_NONE);

  // Wait for operations to complete
  while (total_completed < 2)
  {
    int count = 0;
    err = io_poll(ctx, &completed_ops[total_completed],
                  2 - total_completed, 10000, &count);

    TEST_ASSERT(err == FL_IO_E_NONE);
    TEST_ASSERT(count > 0);

    total_completed += count;
  }

  TEST_ASSERT(total_completed == 2);

  for (unsigned int i = 0; i < 2; ++i)
  {
    // Verify operation result
    fprintf(stderr, "Completion %u: id=%d, result=%d\n", i,
            *(int*)completed_ops[i].user_data,
            completed_ops[i].result);

    TEST_ASSERT(completed_ops[i].result == FL_IO_E_NONE);

    // Verify correct user_data
    int id = *(int*)completed_ops[i].user_data;
    TEST_ASSERT(id >= 1 && id <= 4);
    TEST_ASSERT(!seen[id - 1]);
    seen[id - 1] = true;

    // Send to operation
    if (id == 1)
    {
      TEST_ASSERT(
        completed_ops[i].data.stream.bytes_transferred ==
        strlen(send_buffer));

      fprintf(stdout, "sent %d bytes to %d.%d.%d.%d:%d\n",
              completed_ops[i].data.stream.bytes_transferred,
              ops[0].data.datagram.address.ip.ipv4[0],
              ops[0].data.datagram.address.ip.ipv4[1],
              ops[0].data.datagram.address.ip.ipv4[2],
              ops[0].data.datagram.address.ip.ipv4[3],
              ops[0].data.datagram.address.port);
    }
    // Recv from operation
    else if (id == 2)
    {
      TEST_ASSERT(
        completed_ops[i].data.stream.bytes_transferred ==
        strlen(send_buffer));
      TEST_ASSERT(memcmp(recv_buffer, send_buffer,
                         sizeof(recv_buffer)) == 0);
      TEST_ASSERT(memcmp(ops[1].data.datagram.address.ip.ipv4,
                         ops[0].data.datagram.address.ip.ipv4,
                         4) == 0);

      fprintf(stdout,
              "received %d bytes from %d.%d.%d.%d:%d: %s\n",
              completed_ops[i].data.stream.bytes_transferred,
              ops[1].data.datagram.address.ip.ipv4[0],
              ops[1].data.datagram.address.ip.ipv4[1],
              ops[1].data.datagram.address.ip.ipv4[2],
              ops[1].data.datagram.address.ip.ipv4[3],
              ops[1].data.datagram.address.port, recv_buffer);
    }
  }

  // Assign 0 (Success) to return value
  result = 0;

cleanup:
  if (receiving_socket != FL_INVALID_SOCKET)
    CloseSocket(receiving_socket);
  if (sending_socket != FL_INVALID_SOCKET)
    CloseSocket(sending_socket);
  if (ctx != NULL)
    io_destroy(ctx);
  return result;
}
