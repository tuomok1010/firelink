#include "io_core/io_core.h"
#include "io_error/io_error.h"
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
static FL_Socket OpenReceivingSocket()
{
  int s = socket(AF_INET, SOCK_DGRAM, 0);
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
  addr.sin_port = htons(RECEIVING_PORT);
  addr.sin_addr.s_addr = htonl(INADDR_ANY);

  if (bind(s, (struct sockaddr*)&addr, sizeof(addr)) != 0)
  {
    int err = errno;
    fprintf(stderr, "bind() error %d\n", err);
    close(s);
    return FL_INVALID_SOCKET;
  }

  return s;
}

static FL_Socket OpenSendingSocket()
{
  int s = socket(AF_INET, SOCK_DGRAM, 0);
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

  fl_socket_address_t dst_addr;
  memset(&dst_addr, 0, sizeof(dst_addr));
  dst_addr.family = FL_IO_AF_INET;
  dst_addr.port = RECEIVING_PORT;
  dst_addr.ip.ipv4[0] = 127;
  dst_addr.ip.ipv4[1] = 0;
  dst_addr.ip.ipv4[2] = 0;
  dst_addr.ip.ipv4[3] = 1;

  // Create IO operation for send_to NOTE: scoping in order to
  // test io_operation_t lifetime
  {
    fl_io_operation_t send_to_operation;
    memset(&send_to_operation, 0, sizeof(send_to_operation));

    send_to_operation.type = FL_IO_OP_SEND_TO;
    send_to_operation.handle = (void*)(uintptr_t)sending_socket;
    send_to_operation.user_data = (void*)&user_datas[0];
    send_to_operation.data.datagram.buffer = send_buffer;
    send_to_operation.data.datagram.size = strlen(send_buffer);
    memcpy(&send_to_operation.data.datagram.address, &dst_addr,
           sizeof(send_to_operation.data.datagram.address));

    // Submit send to operation
    err = io_submit(ctx, &send_to_operation);
    TEST_ASSERT(err == FL_IO_E_NONE);
  }

  // Create IO operation for recv_from NOTE: scoping in order to
  // test io_operation_t lifetime
  {
    fl_io_operation_t recv_from_operation;
    memset(&recv_from_operation, 0,
           sizeof(recv_from_operation));

    recv_from_operation.type = FL_IO_OP_RECV_FROM;
    recv_from_operation.handle =
      (void*)(uintptr_t)receiving_socket;
    recv_from_operation.user_data = (void*)&user_datas[1];
    recv_from_operation.data.datagram.buffer = recv_buffer;
    recv_from_operation.data.datagram.size =
      sizeof(recv_buffer);

    // Submit recv from operation
    err = io_submit(ctx, &recv_from_operation);
    TEST_ASSERT(err == FL_IO_E_NONE);
  }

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
        completed_ops[i].data.datagram.bytes_transferred ==
        strlen(send_buffer));
    }
    // Recv from operation
    else if (id == 2)
    {
      TEST_ASSERT(
        completed_ops[i].data.datagram.bytes_transferred ==
        strlen(send_buffer));
      TEST_ASSERT(memcmp(recv_buffer, send_buffer,
                         sizeof(recv_buffer)) == 0);
      TEST_ASSERT(
        memcmp(completed_ops[i].data.datagram.address.ip.ipv4,
               dst_addr.ip.ipv4, 4) == 0);

      fprintf(stdout,
              "received %d bytes from %d.%d.%d.%d:%d: %s\n",
              completed_ops[i].data.datagram.bytes_transferred,
              completed_ops[i].data.datagram.address.ip.ipv4[0],
              completed_ops[i].data.datagram.address.ip.ipv4[1],
              completed_ops[i].data.datagram.address.ip.ipv4[2],
              completed_ops[i].data.datagram.address.ip.ipv4[3],
              completed_ops[i].data.datagram.address.port,
              recv_buffer);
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
