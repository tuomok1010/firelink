#include "io_core/io_core.h"
#include "io_core/io_error.h"

#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

#define LISTENER_PORT (65000U)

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

typedef int FL_FileHandle;
#define FL_INVALID_FILE_HANDLE (-1)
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
static FL_Socket OpenSocket()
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
  addr.sin_port = htons(LISTENER_PORT);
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

static void CloseSocket(FL_Socket s)
{
  closesocket(s);
}

#elif defined(__linux__)
static fl_io_backend_t backend = FL_IO_BACKEND_IO_URING;
static FL_FileHandle GetFileHandle(const char* file)
{
  fprintf(stdout, "Opening file %s\n", file);
  FL_FileHandle h = open(file, O_RDONLY);
  if (h < 0)
  {
    int err = errno;
    fprintf(stderr, "open() error %d\n", err);
    return FL_INVALID_FILE_HANDLE;
  }
  return h;
}

static void CloseFileHandle(FL_FileHandle handle)
{
  close(handle);
}
#endif

int test_accept_connect()
{
  // Initialize return value to 1(Failure)
  int result = 1;

  // Initialize error
  fl_io_error_t err = FL_IO_E_NONE;

  // Socket handle
  FL_Socket s = FL_INVALID_SOCKET;

  // Test user data for the operations
  bool seen[2] = {false, false};
  int user_datas[2] = {1, 2};

  // Buffers for file content
  char buffers[2][512];
  memset(buffers[0], 0, 512);
  memset(buffers[1], 0, 512);

  // Storage for completed operations
  int total_completed = 0;
  fl_io_completion_t completed_ops[2];
  memset(completed_ops, 0, sizeof(completed_ops));

  // IO context
  fl_io_context_t* ctx = NULL;

  // Create IO context
  ctx = io_create(backend);
  TEST_ASSERT(ctx != NULL);

  // Open socket
  s = OpenSocket();
  TEST_ASSERT(s != FL_INVALID_SOCKET);

  // Associate listening socket with IO context
  err = io_associate(ctx, (void*)(uintptr_t)s);
  TEST_ASSERT(err == FL_IO_E_NONE);

  // Create IO operation for accept
  fl_io_operation_t op_accept;
  memset(&op_accept, 0, sizeof(op_accept));
  op_accept.type = FL_IO_OP_ACCEPT;
  op_accept.handle = (void*)(uintptr_t)s;
  op_accept.buffer = buffers[0];
  op_accept.size = sizeof(buffers[0]);
  op_accept.user_data = (void*)&user_datas[0];

  // Submit operation
  err = io_submit(ctx, &op_accept);
  TEST_ASSERT(err == FL_IO_E_NONE);

  // Poll for completions
  while (total_completed < 1)
  {
    int count = 0;
    err = io_poll(ctx, &completed_ops[total_completed],
                  2 - total_completed, 10000, &count);

    TEST_ASSERT(err == FL_IO_E_NONE);
    TEST_ASSERT(count > 0);

    total_completed += count;
  }

  TEST_ASSERT(total_completed == 1);

  for (unsigned int i = 0; i < 1; ++i)
  {
    // Verify operation result
    fprintf(stderr,
            "Completion %u: id=%d, result=%d, bytes=%d\n", i,
            *(int*)completed_ops[i].user_data,
            completed_ops[i].result,
            completed_ops[i].data.transfer.bytes_transferred);

    TEST_ASSERT(completed_ops[i].result == FL_IO_E_NONE);

    // Verify correct user_data
    int id = *(int*)completed_ops[i].user_data;
    TEST_ASSERT(id >= 1 && id <= 3);
    TEST_ASSERT(!seen[id - 1]);
    seen[id - 1] = true;

    // Verify that completed operation matches original
    // operation
    TEST_ASSERT(completed_ops[i].operation == &op_accept);

    if (id == 1)
    {
    }
  }

  // Assign 0 (Success) to return value
  result = 0;

cleanup:
  if (s != FL_INVALID_SOCKET)
    CloseSocket(s);
  if (ctx != NULL)
    io_destroy(ctx);
  return result;
}
