#include "io_core/io_core.h"
#include "io_core/io_error.h"
#include <cerrno>
#include <stdio.h>

#ifdef _WIN32
#include <Windows.h>
typedef HANDLE FL_FileHandle;
#define FL_INVALID_FILE_HANDLE INVALID_HANDLE_VALUE
#elif defined(__linux__)
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdint.h>
typedef int FL_FileHandle;
#define FL_INVALID_FILE_HANDLE (-1)
#endif

#ifdef _WIN32
static fl_io_backend_t backend = FL_IO_BACKEND_IOCP;
FL_FileHandle GetFileHandle(const char* file)
{
  fprintf(stdout, "Opening file %s\n", file);
  FL_FileHandle h = CreateFileA(
    file, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
    FILE_FLAG_OVERLAPPED, // required for IOCP
    NULL);

  if (h == INVALID_HANDLE_VALUE)
  {
    DWORD err = GetLastError();
    fprintf(stderr, "CreateFileA() error %lu\n", err);
    return FL_INVALID_FILE_HANDLE;
  }
  
  return h;
}

void CloseFileHandle(FL_FileHandle handle)
{
    CloseHandle(handle);
}

#elif defined(__linux__)
static fl_io_backend_t backend = FL_IO_BACKEND_IO_URING;
FL_FileHandle GetFileHandle(const char* file)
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

void CloseFileHandle(FL_FileHandle handle)
{
    close(handle);
}
#endif

int main(int argc, char** argv)
{
  FL_FileHandle h_file = GetFileHandle("test_file.txt");
  if (h_file == FL_INVALID_FILE_HANDLE)
  {
    fprintf(stderr, "GetFileHandle() error\n");
    return -1;
  }

  fprintf(stdout, "calling io_create()");
  fl_io_context_t* ctx = io_create(backend);
  if (!ctx)
  {
    fprintf(stderr, "io_create() error\n");
    return 1;
  }

  fl_io_error_t e = io_associate(ctx, (void*)(uintptr_t)h_file);
  if (e != FL_IO_E_NONE)
  {
    fprintf(stderr, "io_associate() error %d\n", e);
    io_destroy(ctx);
    return 1;
  }

  char buffer[512];
  memset(buffer, 0, sizeof(buffer));
  int user_data_test = 1234;

  fl_io_operation_t op;
  op.type = FL_IO_OP_READ;
  op.handle = (void*)(uintptr_t)h_file;
  op.buffer = buffer;
  op.size = sizeof(buffer);
  op.user_data = (void*)&user_data_test;

  e = io_submit(ctx, &op);
  if (e != FL_IO_E_NONE)
  {
    fprintf(stderr, "io_submit() error %d\n", e);
    io_destroy(ctx);
    return 1;
  }

  int completed_count = 0;
  fl_io_completion_t completed_ops[32];
  memset(completed_ops, 0, sizeof(completed_ops));

  e = io_poll(ctx, completed_ops,
              sizeof(completed_ops) / sizeof(completed_ops[0]),
              1000, &completed_count);

  if (e != FL_IO_E_NONE)
  {
    fprintf(stderr, "io_poll() error %d\n", e);
    io_destroy(ctx);
    return 1;
  }

  fprintf(stdout, "Read success! Data:\n");
  fprintf(stdout, "%s", buffer);

  io_destroy(ctx);
  return 0;
}
