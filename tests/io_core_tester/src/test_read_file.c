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

int test_read_file()
{
  // Initialize return value to 1(Failure)
  int result = 1;

  // Initialize error
  fl_io_error_t err = FL_IO_E_NONE;

  // File handle
  FL_FileHandle h_file_1 = FL_INVALID_FILE_HANDLE;

  // Test user data for the operation
  int user_data_test = 1234;

  // Buffer for file content
  char buffer[512];
  memset(buffer, 0, sizeof(buffer));

  // Storage for completed operations
  int completed_count = 0;
  fl_io_completion_t completed_ops[32];
  memset(completed_ops, 0, sizeof(completed_ops));

  // IO context
  fl_io_context_t* ctx = NULL;

  // Open file
  h_file_1 =
    GetFileHandle("../../../../resources/test_file_1.txt");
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
  op.type = FL_IO_OP_READ;
  op.handle = (void*)(uintptr_t)h_file_1;
  op.buffer = buffer;
  op.size = sizeof(buffer);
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
  TEST_ASSERT(completed_ops[0].bytes_transferred == 15);
  TEST_ASSERT(*(int*)completed_ops[0].user_data ==
              user_data_test);
  TEST_ASSERT(strcmp(buffer, "Hello Firelink!") == 0);

  // Assign 0 (Success) ro return value
  result = 0;

cleanup:
  if (h_file_1 != FL_INVALID_FILE_HANDLE)
    CloseFileHandle(h_file_1);
  if (ctx != NULL)
    io_destroy(ctx);
  return result;
}

int test_read_file_multiple()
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
  char paths[3][64] = {"../../../../resources/test_file_1.txt",
                       "../../../../resources/test_file_2.txt",
                       "../../../../resources/test_file_3.txt"};

  // Test user data for the operations
  bool seen[3] = {false, false, false};
  int user_datas[3] = {1, 2, 3};

  // Buffers for file content
  char buffers[3][512];
  memset(buffers[0], 0, 512);
  memset(buffers[1], 0, 512);
  memset(buffers[2], 0xCC, 512);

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
    ops[i].type = FL_IO_OP_READ;
    ops[i].handle = (void*)(uintptr_t)h_files[i];
    ops[i].buffer = buffers[i];
    ops[i].size = sizeof(buffers[i]);
    ops[i].user_data = (void*)&user_datas[i];

    // Test offset with operation 1
    if (i == 0)
      ops[i].offset = 1;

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
            "Completion %u: id=%d, result=%d, bytes=%d\n", i,
            *(int*)completed_ops[i].user_data,
            completed_ops[i].result,
            completed_ops[i].bytes_transferred);

    TEST_ASSERT(completed_ops[i].result == FL_IO_E_NONE);

    // Verify correct user_data
    int id = *(int*)completed_ops[i].user_data;
    TEST_ASSERT(id >= 1 && id <= 3);
    TEST_ASSERT(!seen[id - 1]);
    seen[id - 1] = true;

    // Verify that completed operation matches original
    // operation
    TEST_ASSERT(completed_ops[i].operation == &ops[id - 1]);

    if (id == 1)
    {
      TEST_ASSERT(completed_ops[i].bytes_transferred == 14);
      TEST_ASSERT(memcmp(buffers[0], "ello Firelink!", 15) ==
                  0);
    }
    else if (id == 2)
    {
      TEST_ASSERT(completed_ops[i].bytes_transferred == 512);
      for (size_t j = 0; j < 512; ++j)
        TEST_ASSERT(buffers[1][j] == 'A');
    }
    else if (id == 3)
    {
      TEST_ASSERT(completed_ops[i].bytes_transferred == 0);
      for (size_t j = 0; j < 512; ++j)
        TEST_ASSERT(buffers[2][j] == (char)0xCC);
    }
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

int main(void)
{
  int failures = 0;

  failures += test_read_file();
  failures += test_read_file_multiple();

  if (failures == 0)
  {
    printf("ALL TESTS PASSED!\n");
    return 0;
  }

  printf("%d TEST(S) FAILED!\n", failures);
  return 1;
}
