#ifdef _WIN32
#include "iocp_core.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <Windows.h>
#include <stdlib.h>

typedef struct
{
  HANDLE iocp_handle;
} iocp_backend_data_t;

typedef struct
{
  OVERLAPPED ov;
} iocp_op_user_data_t;

static DWORD WINAPI iocp_completion_thread(LPVOID param);

static const struct fl_io_backend_vtable iocp_vtable = {
  .init = iocp_init,
  .submit = iocp_submit,
  .poll = iocp_poll,
  .cancel = iocp_cancel,
  .destroy = iocp_destroy,
};

fl_io_error_t iocp_init(fl_io_context_t* ctx)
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
    return map_error((int)err);
  }

  ctx->backend_data = data;
  return FL_IO_E_NONE;
}

fl_io_error_t iocp_submit(fl_io_context_t* ctx,
                          fl_io_operation_t* op)
{
  fl_io_error_t res = 0;
  switch (op->type)
  {
    case IO_OP_READ:
      res = iocp_read_file(ctx, op);
      break;
    case IO_OP_WRITE:
      res = iocp_write_file(ctx, op);
      break;
    case IO_OP_ACCEPT:
      res = iocp_accept(ctx, op);
      break;
    case IO_OP_CONNECT:
      res = iocp_connect(ctx, op);
      break;
    case IO_OP_SEND:
      res = iocp_send(ctx, op);
      break;
    case IO_OP_SEND_TO:
      res = iocp_send_to(ctx, op);
      break;
    case IO_OP_RECV:
      res = iocp_recv(ctx, op);
      break;
    case IO_OP_RECV_FROM:
      res = iocp_recv_from(ctx, op);
      break;
    case IO_OP_DISCONNECT:
      res = iocp_disconnect(ctx, op);
      break;
    case IO_OP_TIMEOUT:
      res = iocp_timeout(ctx, op);
      break;
    default:
      res = FL_IO_E_OPERATION_NOT_SUPPORTED;
      break;
  }

  return res;
}

fl_io_error_t iocp_poll(fl_io_context_t* ctx,
                        fl_io_completion_t* completions,
                        size_t capacity, int timeout_ms)
{

  return FL_IO_E_UNKNOWN;
}

fl_io_error_t iocp_cancel(fl_io_context_t* ctx,
                          fl_io_operation_t* op)
{

  return FL_IO_E_UNKNOWN;
}

fl_io_error_t iocp_destroy(fl_io_context_t* ctx)
{

  return FL_IO_E_UNKNOWN;
}

static fl_io_error_t iocp_associate(fl_io_context_t* ctx,
                                    void* handle)
{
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

  op->user_data = (void*)op_data;
  BOOL res = ReadFile((HANDLE)op->handle, op->buffer, op->size,
                      NULL, &op_data->ov);
  if (res != TRUE)
  {
    DWORD err = GetLastError();
    if (err != ERROR_IO_PENDING)
    {
      free(op_data);
      return map_error((int)err);
    }
  }

  return FL_IO_E_NONE;
}

static fl_io_error_t iocp_write_file(fl_io_context_t* ctx,
                                     fl_io_operation_t* op)
{
  return FL_IO_E_UNKNOWN;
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
