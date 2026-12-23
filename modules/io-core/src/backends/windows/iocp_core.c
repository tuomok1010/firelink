#ifdef _WIN32
#include "iocp_core.h"
#include "../../io_backend_error.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <Windows.h>
#include <stdlib.h>
#include <stdio.h>

#define FL_STATUS_END_OF_FILE (0xC0000011UL)

static fl_io_error_t iocp_init(fl_io_context_t* ctx);
static fl_io_error_t iocp_submit(fl_io_context_t* ctx,
                                 fl_io_operation_t* op);
static fl_io_error_t iocp_poll(fl_io_context_t* ctx,
                               fl_io_completion_t* completions,
                               size_t capacity, int timeout_ms,
                               int* n_completions);
static fl_io_error_t iocp_cancel(fl_io_context_t* ctx,
                                 fl_io_operation_t* op);
static fl_io_error_t iocp_destroy(fl_io_context_t* ctx);

static fl_io_error_t iocp_associate(fl_io_context_t* ctx,
                                    void* handle);

static fl_io_error_t iocp_read_file(fl_io_context_t* ctx,
                                    fl_io_operation_t* op);
static fl_io_error_t iocp_write_file(fl_io_context_t* ctx,
                                     fl_io_operation_t* op);
static fl_io_error_t iocp_accept(fl_io_context_t* ctx,
                                 fl_io_operation_t* op);
static fl_io_error_t iocp_connect(fl_io_context_t* ctx,
                                  fl_io_operation_t* op);
static fl_io_error_t iocp_send(fl_io_context_t* ctx,
                               fl_io_operation_t* op);
static fl_io_error_t iocp_send_to(fl_io_context_t* ctx,
                                  fl_io_operation_t* op);
static fl_io_error_t iocp_recv(fl_io_context_t* ctx,
                               fl_io_operation_t* op);
static fl_io_error_t iocp_recv_from(fl_io_context_t* ctx,
                                    fl_io_operation_t* op);
static fl_io_error_t iocp_disconnect(fl_io_context_t* ctx,
                                     fl_io_operation_t* op);
static fl_io_error_t iocp_timeout(fl_io_context_t* ctx,
                                  fl_io_operation_t* op);

/* IOCP helpers */
static void
iocp_process_completion(const OVERLAPPED_ENTRY* entry,
                        fl_io_completion_t* completion);

typedef struct
{
  HANDLE iocp_handle;
} iocp_backend_data_t;

typedef struct
{
  OVERLAPPED ov;
  fl_io_operation_t* op;
} iocp_op_user_data_t;

static const struct fl_io_backend_vtable iocp_vtable = {
  .init = iocp_init,
  .submit = iocp_submit,
  .poll = iocp_poll,
  .cancel = iocp_cancel,
  .destroy = iocp_destroy,
  .associate = iocp_associate};

static fl_io_error_t iocp_init(fl_io_context_t* ctx) // TODO: Get extended socket functions!!!
{
  iocp_backend_data_t* data =
    (iocp_backend_data_t*)calloc(1, sizeof(*data));
  if (data == NULL)
    return FL_IO_E_UNKNOWN;

  data->iocp_handle =
    CreateIoCompletionPort(INVALID_HANDLE_VALUE, NULL, 0, 0);

  if (data->iocp_handle == NULL)
  {
    DWORD err = GetLastError();
    free(data);
    return map_win_sys_error(err);
  }

  ctx->backend_data = data;
  return FL_IO_E_NONE;
}

static fl_io_error_t iocp_submit(fl_io_context_t* ctx,
                                 fl_io_operation_t* op)
{
  fl_io_error_t res = 0;
  switch (op->type)
  {
    case FL_IO_OP_READ:
      res = iocp_read_file(ctx, op);
      break;
    case FL_IO_OP_WRITE:
      res = iocp_write_file(ctx, op);
      break;
    case FL_IO_OP_ACCEPT:
      res = iocp_accept(ctx, op);
      break;
    case FL_IO_OP_CONNECT:
      res = iocp_connect(ctx, op);
      break;
    case FL_IO_OP_SEND:
      res = iocp_send(ctx, op);
      break;
    case FL_IO_OP_SEND_TO:
      res = iocp_send_to(ctx, op);
      break;
    case FL_IO_OP_RECV:
      res = iocp_recv(ctx, op);
      break;
    case FL_IO_OP_RECV_FROM:
      res = iocp_recv_from(ctx, op);
      break;
    case FL_IO_OP_DISCONNECT:
      res = iocp_disconnect(ctx, op);
      break;
    case FL_IO_OP_TIMEOUT:
      res = iocp_timeout(ctx, op);
      break;
    default:
      res = FL_IO_E_OPERATION_NOT_SUPPORTED;
      break;
  }

  return res;
}

static fl_io_error_t iocp_poll(fl_io_context_t* ctx,
                               fl_io_completion_t* completions,
                               size_t capacity, int timeout_ms,
                               int* n_completions)
{
  iocp_backend_data_t* data =
    (iocp_backend_data_t*)ctx->backend_data;

  LPOVERLAPPED_ENTRY entries =
    (LPOVERLAPPED_ENTRY)calloc(capacity, sizeof(*entries));

  ULONG removed = 0;
  BOOL res = GetQueuedCompletionStatusEx(
    data->iocp_handle, entries, (ULONG)capacity, &removed,
    (DWORD)timeout_ms, FALSE);

  if (res != TRUE)
  {
    DWORD err = GetLastError();
    free(entries);

    if (err == WAIT_TIMEOUT)
    {
      *n_completions = 0;
      return FL_IO_E_NONE;
    }

    return map_win_sys_error(err);
  }

  for (unsigned int i = 0; i < removed; ++i)
  {
    iocp_process_completion(&entries[i], &completions[i]);
  }

  *n_completions = (int)removed;
  free(entries);
  return FL_IO_E_NONE;
}

static void
iocp_process_completion(const OVERLAPPED_ENTRY* entry,
                        fl_io_completion_t* completion)
{
  LPOVERLAPPED ov = entry->lpOverlapped;
  fprintf(stderr,
          "IOCP completion: status=0x%08lX, bytes=%lu\n",
          (unsigned long)ov->Internal,
          (unsigned long)entry->dwNumberOfBytesTransferred);

  iocp_op_user_data_t* op_user_data = (iocp_op_user_data_t*)ov;
  completion->operation = op_user_data->op;
  completion->user_data = op_user_data->op->user_data;

  switch (op_user_data->op->type)
  {
    case FL_IO_OP_READ:
    {
      if (ov->Internal == FL_STATUS_END_OF_FILE)
      {
        // EOF is a successful zero-byte read.
        completion->result = FL_IO_E_NONE;
        completion->data.transfer.bytes_transferred = 0;
      }
      else
      {
        completion->result =
          map_win_ntstatus((int)ov->Internal);

        completion->data.transfer.bytes_transferred =
          entry->dwNumberOfBytesTransferred;
      }
    }
    break;

    case FL_IO_OP_WRITE:
    {
      completion->result = map_win_ntstatus((int)ov->Internal);
      completion->data.transfer.bytes_transferred =
        entry->dwNumberOfBytesTransferred;
    }
    break;
  }

  free(op_user_data);
}

static fl_io_error_t iocp_cancel(fl_io_context_t* ctx,
                                 fl_io_operation_t* op)
{

  return FL_IO_E_UNKNOWN;
}

static fl_io_error_t iocp_destroy(fl_io_context_t* ctx)
{
  iocp_backend_data_t* data =
    (iocp_backend_data_t*)ctx->backend_data;
  CloseHandle(data->iocp_handle);
  free(ctx->backend_data);
  ctx->backend_data = NULL;
  return FL_IO_E_NONE;
}

static fl_io_error_t iocp_associate(fl_io_context_t* ctx,
                                    void* handle)
{
  iocp_backend_data_t* data =
    (iocp_backend_data_t*)ctx->backend_data;

  HANDLE res = CreateIoCompletionPort(
    (HANDLE)handle, data->iocp_handle, (ULONG_PTR)handle, 0);

  if (res == NULL)
  {
    DWORD err = GetLastError();
    return map_win_sys_error(err);
  }

  return FL_IO_E_NONE;
}

const struct fl_io_backend_vtable* fl_backend_iocp(void)
{
  return &iocp_vtable;
}

static fl_io_error_t iocp_read_file(fl_io_context_t* ctx,
                                    fl_io_operation_t* op)
{
  iocp_op_user_data_t* op_data =
    (iocp_op_user_data_t*)calloc(1, sizeof(*op_data));

  if (op_data == NULL)
    return FL_IO_E_UNKNOWN;

  op_data->op = op;
  op_data->ov.Offset = (DWORD)(op->offset & 0xFFFFFFFFULL);
  op_data->ov.OffsetHigh = (DWORD)(op->offset >> 32);
  BOOL res = ReadFile((HANDLE)op->handle, op->buffer, op->size,
                      NULL, &op_data->ov);
  if (res != TRUE)
  {
    DWORD err = GetLastError();
    if (err != ERROR_IO_PENDING)
    {
      free(op_data);
      return map_win_sys_error(err);
    }
  }

  return FL_IO_E_NONE;
}

static fl_io_error_t iocp_write_file(fl_io_context_t* ctx,
                                     fl_io_operation_t* op)
{
  iocp_op_user_data_t* op_data =
    (iocp_op_user_data_t*)calloc(1, sizeof(*op_data));

  if (op_data == NULL)
    return FL_IO_E_UNKNOWN;

  op_data->op = op;
  op_data->ov.Offset = (DWORD)(op->offset & 0xFFFFFFFFULL);
  op_data->ov.OffsetHigh = (DWORD)(op->offset >> 32);
  BOOL res = WriteFile((HANDLE)op->handle, op->buffer, op->size,
                       NULL, &op_data->ov);
  if (res != TRUE)
  {
    DWORD err = GetLastError();
    if (err != ERROR_IO_PENDING)
    {
      free(op_data);
      return map_win_sys_error(err);
    }
  }

  return FL_IO_E_NONE;
}
static fl_io_error_t iocp_accept(fl_io_context_t* ctx,
                                 fl_io_operation_t* op)
{
  return FL_IO_E_UNKNOWN;
}

static fl_io_error_t iocp_connect(fl_io_context_t* ctx,
                                  fl_io_operation_t* op)
{
  return FL_IO_E_UNKNOWN;
}

static fl_io_error_t iocp_send(fl_io_context_t* ctx,
                               fl_io_operation_t* op)
{
  return FL_IO_E_UNKNOWN;
}

static fl_io_error_t iocp_send_to(fl_io_context_t* ctx,
                                  fl_io_operation_t* op)
{
  return FL_IO_E_UNKNOWN;
}

static fl_io_error_t iocp_recv(fl_io_context_t* ctx,
                               fl_io_operation_t* op)
{
  return FL_IO_E_UNKNOWN;
}

static fl_io_error_t iocp_recv_from(fl_io_context_t* ctx,
                                    fl_io_operation_t* op)
{
  return FL_IO_E_UNKNOWN;
}

static fl_io_error_t iocp_disconnect(fl_io_context_t* ctx,
                                     fl_io_operation_t* op)
{
  return FL_IO_E_UNKNOWN;
}

static fl_io_error_t iocp_timeout(fl_io_context_t* ctx,
                                  fl_io_operation_t* op)
{
  return FL_IO_E_UNKNOWN;
}

#endif
