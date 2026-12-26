#include "io_core/io_core.h"
#include "io_core/io_error.h"

#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

#ifdef _WIN32
#include <Windows.h>

typedef HANDLE FL_FileHandle;
#define FL_INVALID_FILE_HANDLE INVALID_HANDLE_VALUE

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
static FL_FileHandle GetFileHandle(const char* file)
{
  fprintf(stdout, "Opening file %s\n", file);
  FL_FileHandle h = CreateFileA(
    file, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS,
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

static void CloseFileHandle(FL_FileHandle handle)
{
  CloseHandle(handle);
}

#elif defined(__linux__)
static fl_io_backend_t backend = FL_IO_BACKEND_IO_URING;
static FL_FileHandle GetFileHandle(const char* file)
{
  fprintf(stdout, "Opening file %s\n", file);
  FL_FileHandle h =
    open(file, O_WRONLY | O_CREAT | O_TRUNC, 0644);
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

static int verify_file_contents(const char* path,
                                const void* expected,
                                size_t expected_size)
{
  FILE* file = fopen(path, "rb");

  if (!file)
    return 0;

  unsigned char buffer[512];

  size_t bytes_read = fread(buffer, 1, sizeof(buffer), file);

  fclose(file);

  if (bytes_read != expected_size)
    return 0;

  return memcmp(buffer, expected, expected_size) == 0;
}

int test_write_file()
{
  // Initialize return value to 1(Failure)
  int result = 1;

  // Initialize error
  fl_io_error_t err = FL_IO_E_NONE;

  // File handle
  FL_FileHandle h_file_1 = FL_INVALID_FILE_HANDLE;

  // Test user data for the operation
  int user_data_test = 1234;

  // Data to write
  const char* data_str = "test\ntest";

  // Storage for completed operations
  int completed_count = 0;
  fl_io_completion_t completed_ops[32];
  memset(completed_ops, 0, sizeof(completed_ops));

  // IO context
  fl_io_context_t* ctx = NULL;

  // Open file
  h_file_1 = GetFileHandle("test_write_file_1.txt");
  TEST_ASSERT(h_file_1 != FL_INVALID_FILE_HANDLE);

  // Create IO context
  ctx = io_create(backend);
  TEST_ASSERT(ctx != NULL);

  // Associate handle with IO context
  err = io_associate(ctx, (void*)(uintptr_t)h_file_1);
  TEST_ASSERT(err == FL_IO_E_NONE);

  // Create IO operation
  fl_io_operation_t op;
  memset(&op, 0, sizeof(op));
  op.type = FL_IO_OP_WRITE;
  op.handle = (void*)(uintptr_t)h_file_1;
  op.data.file.buffer = (void*)data_str;
  op.data.file.size = strlen(data_str);
  op.user_data = (void*)&user_data_test;

  // Submit operation
  err = io_submit(ctx, &op);
  TEST_ASSERT(err == FL_IO_E_NONE);

  // Poll for completion(s)
  err =
    io_poll(ctx, completed_ops,
            sizeof(completed_ops) / sizeof(completed_ops[0]),
            10000, &completed_count);

  TEST_ASSERT(err == FL_IO_E_NONE);
  TEST_ASSERT(completed_count == 1);
  TEST_ASSERT(completed_ops[0].operation == &op);
  TEST_ASSERT(completed_ops[0].result == FL_IO_E_NONE);
  TEST_ASSERT(completed_ops[0].data.transfer.bytes_transferred ==
              strlen(data_str));
  TEST_ASSERT(*(int*)completed_ops[0].user_data ==
              user_data_test);

  // Close file
  CloseFileHandle(h_file_1);
  h_file_1 = FL_INVALID_FILE_HANDLE;

  // Verify file content
  TEST_ASSERT(verify_file_contents("test_write_file_1.txt",
                                   data_str, strlen(data_str)));

  // Assign 0 (Success) ro return value
  result = 0;

cleanup:
  if (h_file_1 != FL_INVALID_FILE_HANDLE)
    CloseFileHandle(h_file_1);
  if (ctx != NULL)
    io_destroy(ctx);
  return result;
}

int test_write_file_multiple()
{
  // Initialize return value to 1(Failure)
  int result = 1;

  // Initialize error
  fl_io_error_t err = FL_IO_E_NONE;

  // File handles
  FL_FileHandle h_files[3] = {FL_INVALID_FILE_HANDLE,
                              FL_INVALID_FILE_HANDLE,
                              FL_INVALID_FILE_HANDLE};

  // File paths
  char paths[3][64] = {"test_write_file_multiple_1.txt",
                       "test_write_file_multiple_2.txt",
                       "test_write_file_multiple_3.txt"};

  // Test user data for the operations
  bool seen[3] = {false, false, false};
  int user_datas[3] = {1, 2, 3};

  // Buffers for file content
  char buffers[3][512];
  memset(buffers[0], 0, 512);
  memset(buffers[1], 0, 512);
  memset(buffers[2], 0xCC, 512);

  snprintf(buffers[0], sizeof(buffers[0]), "%s",
           "test write 1");
  snprintf(buffers[1], sizeof(buffers[1]), "%s",
           "test write 2");
  snprintf(buffers[2], sizeof(buffers[2]), "%s",
           "test write 3");

  // Operations (must remain valid until IO completion
  fl_io_operation_t ops[3];
  memset(ops, 0, sizeof(ops));

  // Completed operations
  int total_completed = 0;
  fl_io_completion_t completed_ops[3];
  memset(completed_ops, 0, sizeof(completed_ops));

  // IO context
  fl_io_context_t* ctx = NULL;

  // Create IO context
  ctx = io_create(backend);
  TEST_ASSERT(ctx != NULL);

  for (unsigned int i = 0; i < 3; ++i)
  {
    // Open file
    h_files[i] = GetFileHandle(paths[i]);
    TEST_ASSERT(h_files[i] != FL_INVALID_FILE_HANDLE);

    // Associate handle with IO context
    err = io_associate(ctx, (void*)(uintptr_t)h_files[i]);
    TEST_ASSERT(err == FL_IO_E_NONE);

    // Fill operation data
    ops[i].type = FL_IO_OP_WRITE;
    ops[i].handle = (void*)(uintptr_t)h_files[i];
    ops[i].data.file.buffer = buffers[i];
    ops[i].data.file.size = strlen(buffers[i]);
    ops[i].user_data = (void*)&user_datas[i];

    // Submit operation
    err = io_submit(ctx, &ops[i]);
    TEST_ASSERT(err == FL_IO_E_NONE);

    /* NOTE: IMPORTANT
          if an assertion fails after submission, some
          operations might still be outstanding!

         Jumping straight to cleanup could destroy the context
       and return while the kernel still references stack
       buffers.
       */
  }

  // Poll for completions
  while (total_completed < 3)
  {
    int count = 0;
    err = io_poll(ctx, &completed_ops[total_completed],
                  3 - total_completed, 10000, &count);

    TEST_ASSERT(err == FL_IO_E_NONE);
    TEST_ASSERT(count > 0);

    total_completed += count;
  }

  TEST_ASSERT(total_completed == 3);

  for (unsigned int i = 0; i < 3; ++i)
  {
    // Verify operation result
    fprintf(stderr,
            "Completion %u: id=%d, result=%d, bytes=%u\n", i,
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
    TEST_ASSERT(completed_ops[i].operation == &ops[id - 1]);

    // Verify bytes transferred
    TEST_ASSERT(completed_ops[i].data.transfer.bytes_transferred ==
                strlen(buffers[id - 1]));

    // Close handle
    CloseFileHandle(h_files[id - 1]);
    h_files[id - 1] = FL_INVALID_FILE_HANDLE;

    // Verify file contents
    TEST_ASSERT(verify_file_contents(
      paths[id - 1], buffers[id - 1], strlen(buffers[id - 1])));
  }

  // Verify all user data checked
  for (unsigned int i = 0; i < 3; ++i)
    TEST_ASSERT(seen[i] != false);

  // Assign 0 (Success) ro return value
  result = 0;

cleanup:
  if (h_files[0] != FL_INVALID_FILE_HANDLE)
    CloseFileHandle(h_files[0]);
  if (h_files[1] != FL_INVALID_FILE_HANDLE)
    CloseFileHandle(h_files[1]);
  if (h_files[2] != FL_INVALID_FILE_HANDLE)
    CloseFileHandle(h_files[2]);
  if (ctx != NULL)
    io_destroy(ctx);
  return result;
}

int test_write_file_offset()
{
  // Initialize return value to 1(Failure)
  int result = 1;

  // Initialize error
  fl_io_error_t err = FL_IO_E_NONE;

  // File handle
  FL_FileHandle h_file_1 = FL_INVALID_FILE_HANDLE;

  // Test user data for the operation
  int user_data = 1;
  int user_data_offset = 2;

  // Data to write
  const char* data_str = "test";
  const char* data_offset = "offset";

  // Storage for completed operations
  int completed_count = 0;
  fl_io_completion_t completed_ops[32];
  memset(completed_ops, 0, sizeof(completed_ops));

  // IO context
  fl_io_context_t* ctx = NULL;

  // Open file
  h_file_1 = GetFileHandle("test_write_file_offset.txt");
  TEST_ASSERT(h_file_1 != FL_INVALID_FILE_HANDLE);

  // Create IO context
  ctx = io_create(backend);
  TEST_ASSERT(ctx != NULL);

  // Associate handle with IO context
  err = io_associate(ctx, (void*)(uintptr_t)h_file_1);
  TEST_ASSERT(err == FL_IO_E_NONE);

  // Create IO operation for data
  fl_io_operation_t op;
  memset(&op, 0, sizeof(op));
  op.type = FL_IO_OP_WRITE;
  op.handle = (void*)(uintptr_t)h_file_1;
  op.data.file.buffer = (void*)data_str;
  op.data.file.size = strlen(data_str);
  op.user_data = (void*)&user_data;

  // Submit data
  err = io_submit(ctx, &op);
  TEST_ASSERT(err == FL_IO_E_NONE);

  // Poll for completion(s)
  err =
    io_poll(ctx, completed_ops,
            sizeof(completed_ops) / sizeof(completed_ops[0]),
            10000, &completed_count);

  TEST_ASSERT(err == FL_IO_E_NONE);
  TEST_ASSERT(completed_count == 1);
  TEST_ASSERT(completed_ops[0].operation == &op);
  TEST_ASSERT(completed_ops[0].result == FL_IO_E_NONE);
  TEST_ASSERT(completed_ops[0].data.transfer.bytes_transferred ==
              strlen(data_str));
  TEST_ASSERT(*(int*)completed_ops[0].user_data == user_data);

  // Create IO operation for offset data
  fl_io_operation_t op2;
  memset(&op2, 0, sizeof(op2));
  op2.type = FL_IO_OP_WRITE;
  op2.handle = (void*)(uintptr_t)h_file_1;
  op2.data.file.buffer = (void*)data_offset;
  op2.data.file.size = strlen(data_offset);
  op2.data.file.offset = strlen(data_str);
  op2.user_data = (void*)&user_data_offset;

  // Submit offset data
  err = io_submit(ctx, &op2);
  TEST_ASSERT(err == FL_IO_E_NONE);

  // Poll for completion(s)
  err = io_poll(
    ctx, completed_ops + 1,
    sizeof(completed_ops) / sizeof(completed_ops[0]) - 1, 10000,
    &completed_count);

  TEST_ASSERT(err == FL_IO_E_NONE);
  TEST_ASSERT(completed_count == 1);
  TEST_ASSERT(completed_ops[1].operation == &op2);
  TEST_ASSERT(completed_ops[1].result == FL_IO_E_NONE);
  TEST_ASSERT(completed_ops[1].data.transfer.bytes_transferred ==
              strlen(data_offset));
  TEST_ASSERT(*(int*)completed_ops[1].user_data ==
              user_data_offset);

  // Close file
  CloseFileHandle(h_file_1);
  h_file_1 = FL_INVALID_FILE_HANDLE;

  // Verify file contents
  const char* expected = "testoffset";
  TEST_ASSERT(verify_file_contents("test_write_file_offset.txt",
                                   expected, strlen(expected)));

  // Assign 0 (Success) ro return value
  result = 0;

cleanup:
  if (h_file_1 != FL_INVALID_FILE_HANDLE)
    CloseFileHandle(h_file_1);
  if (ctx != NULL)
    io_destroy(ctx);
  return result;
}
