#include "io_core/io_core.h"
#include "io_error/io_error.h"
#include "test_send_recv.h"

#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

#define LISTENING_PORT (65000U) // Port for listening socket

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
static FL_Socket OpenListeningSocket()
{
  SOCKET s = WSASocketW(AF_INET, SOCK_STREAM, 0, NULL, 0,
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
  addr.sin_port = htons(LISTENING_PORT);
  addr.sin_addr.S_un.S_addr = htonl(INADDR_ANY);

  if (bind(s, (struct sockaddr*)&addr, sizeof(addr)) != 0)
  {
    DWORD err = WSAGetLastError();
    fprintf(stderr, "bind() error %lu\n", err);
    closesocket(s);
    return FL_INVALID_SOCKET;
  }

  if (listen(s, 5) != 0)
  {
    DWORD err = WSAGetLastError();
    fprintf(stderr, "listen() error %lu\n", err);
    closesocket(s);
    return FL_INVALID_SOCKET;
  }

  return s;
}

static FL_Socket OpenConnectingSocket()
{
  SOCKET s = WSASocketW(AF_INET, SOCK_STREAM, 0, NULL, 0,
                        WSA_FLAG_OVERLAPPED);
  if (s == INVALID_SOCKET)
  {
    DWORD err = WSAGetLastError();
    fprintf(stderr, "WSASocketW() error %lu\n", err);
    return FL_INVALID_SOCKET;
  }

  struct sockaddr_in addr;
  addr.sin_family = AF_INET;
  addr.sin_port = htons(0);
  addr.sin_addr.S_un.S_addr = htonl(INADDR_LOOPBACK);

  if (bind(s, (struct sockaddr*)&addr, sizeof(addr)) != 0)
  {
    DWORD err = WSAGetLastError();
    fprintf(stderr, "bind() error %lu\n", err);
    closesocket(s);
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

int test_send_recv()
{
  // Initialize return value to 1(Failure)
  int result = 1;

  // Initialize error
  fl_io_error_t err = FL_IO_E_NONE;

  // Socket handles
  FL_Socket listening_socket = FL_INVALID_SOCKET;
  FL_Socket accepted_socket = FL_INVALID_SOCKET;
  FL_Socket connecting_socket = FL_INVALID_SOCKET;

  // Test user data for the operations
  bool seen[4] = {false, false, false, false};
  int user_datas[4] = {
    1, 2, 3, 4}; // 1 = accept, 2 = connect, 3 = send, 4 = recv

  // Storage for completed operations
  int total_completed = 0;
  fl_io_completion_t completed_ops[4];
  memset(completed_ops, 0, sizeof(completed_ops));

  // IO context
  fl_io_context_t* ctx = NULL;

  // Create IO context
  ctx = io_create(backend);
  TEST_ASSERT(ctx != NULL);

  // Open listening socket
  listening_socket = OpenListeningSocket();
  TEST_ASSERT(listening_socket != FL_INVALID_SOCKET);

  // Open connecting socket
  connecting_socket = OpenConnectingSocket();
  TEST_ASSERT(connecting_socket != FL_INVALID_SOCKET);

  // Associate listening socket with IO context
  err = io_associate(ctx, (void*)(uintptr_t)listening_socket);
  TEST_ASSERT(err == FL_IO_E_NONE);

  // Associate connecting socket with IO context
  err = io_associate(ctx, (void*)(uintptr_t)connecting_socket);
  TEST_ASSERT(err == FL_IO_E_NONE);

  // Create IO operation for accept NOTE: scoping in order to
  // test io_operation_t lifetime
  {
    fl_io_operation_t accept_op;
    memset(&accept_op, 0, sizeof(accept_op));

    accept_op.type = FL_IO_OP_ACCEPT;
    accept_op.handle = (void*)(uintptr_t)listening_socket;
    accept_op.user_data = (void*)&user_datas[0];

    // Submit accept operation
    err = io_submit(ctx, &accept_op);
    TEST_ASSERT(err == FL_IO_E_NONE);
  }

  // Create IO operation for connect NOTE: scoping in order to
  // test io_operation_t lifetime
  {
    fl_io_operation_t connect_op;
    memset(&connect_op, 0, sizeof(connect_op));

    connect_op.type = FL_IO_OP_CONNECT;
    connect_op.handle = (void*)(uintptr_t)connecting_socket;
    connect_op.user_data = (void*)&user_datas[1];
    connect_op.data.connect.address.family = FL_IO_AF_INET;
    connect_op.data.connect.address.port = 65000;
    connect_op.data.connect.address.ip.ipv4[0] = 127;
    connect_op.data.connect.address.ip.ipv4[1] = 0;
    connect_op.data.connect.address.ip.ipv4[2] = 0;
    connect_op.data.connect.address.ip.ipv4[3] = 1;

    // Submit connect operation
    err = io_submit(ctx, &connect_op);
    TEST_ASSERT(err == FL_IO_E_NONE);
  }

  // Wait for accept and connect to complete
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
    TEST_ASSERT(completed_ops[i].result == FL_IO_E_NONE);
    int id = *(int*)completed_ops[i].user_data;

    // Accept operation
    if (id == 1)
    {
      accepted_socket = (FL_Socket)(uintptr_t)completed_ops[i]
                          .data.accept.socket;
    }
  }

  // Buffers for sending and receiving
  char send_buffer[512];
  char recv_buffer[512];
  memset(send_buffer, 0, 512);
  memset(recv_buffer, 0, 512);

  snprintf(send_buffer, sizeof(send_buffer), "test");

  // Create IO operation for send NOTE: scoping in order to
  // test io_operation_t lifetime
  {
    fl_io_operation_t send_op;
    memset(&send_op, 0, sizeof(send_op));

    send_op.type = FL_IO_OP_SEND;
    send_op.handle = (void*)(uintptr_t)connecting_socket;
    send_op.user_data = (void*)&user_datas[2];
    send_op.data.stream.buffer = send_buffer;
    send_op.data.stream.size = strlen(send_buffer);

    // Submit send operation
    err = io_submit(ctx, &send_op);
    TEST_ASSERT(err == FL_IO_E_NONE);
  }

  // Create IO operation for recv NOTE: scoping in order to
  // test io_operation_t lifetime
  {
    fl_io_operation_t recv_op;
    memset(&recv_op, 0, sizeof(recv_op));

    recv_op.type = FL_IO_OP_RECV;
    recv_op.handle = (void*)(uintptr_t)accepted_socket;
    recv_op.user_data = (void*)&user_datas[3];
    recv_op.data.stream.buffer = recv_buffer;
    recv_op.data.stream.size = sizeof(recv_buffer);

    // Submit recv operation
    err = io_submit(ctx, &recv_op);
    TEST_ASSERT(err == FL_IO_E_NONE);
  }

  // Wait for send and recv to complete
  while (total_completed < 4)
  {
    int count = 0;
    err = io_poll(ctx, &completed_ops[total_completed],
                  4 - total_completed, 10000, &count);

    TEST_ASSERT(err == FL_IO_E_NONE);
    TEST_ASSERT(count > 0);

    total_completed += count;
  }

  for (unsigned int i = 0; i < 4; ++i)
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

    // Send operation
    if (id == 3)
    {
      TEST_ASSERT(
        completed_ops[i].data.stream.bytes_transferred ==
        strlen(send_buffer));

      fprintf(stdout, "sent %d bytes\n",
              completed_ops[i].data.stream.bytes_transferred);
    }
    // Recv operation
    else if (id == 4)
    {
      TEST_ASSERT(
        completed_ops[i].data.stream.bytes_transferred ==
        strlen(send_buffer));
      TEST_ASSERT(memcmp(recv_buffer, send_buffer,
                         sizeof(recv_buffer)) == 0);

      fprintf(stdout, "received %d bytes: %s\n",
              completed_ops[i].data.stream.bytes_transferred,
              recv_buffer);
    }
  }

  // Assign 0 (Success) to return value
  result = 0;

cleanup:
  if (listening_socket != FL_INVALID_SOCKET)
    CloseSocket(listening_socket);
  if (connecting_socket != FL_INVALID_SOCKET)
    CloseSocket(connecting_socket);
  if (accepted_socket != FL_INVALID_SOCKET)
    CloseSocket(connecting_socket);
  if (ctx != NULL)
    io_destroy(ctx);
  return result;
}
