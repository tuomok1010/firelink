#include "select_core.h"

#include <stdlib.h>
#include <stdio.h>

static fl_io_error_t select_init(fl_io_context_t* ctx);
static fl_io_error_t select_submit(fl_io_context_t* ctx,
                                 fl_io_operation_t* op);
static fl_io_error_t select_poll(fl_io_context_t* ctx,
                               fl_io_completion_t* completions,
                               size_t capacity, int timeout_ms,
                               int* n_completions);
static fl_io_error_t select_cancel(fl_io_context_t* ctx,
                                 fl_io_operation_t* op);
static fl_io_error_t select_destroy(fl_io_context_t* ctx);

static fl_io_error_t select_associate(fl_io_context_t* ctx,
                                    void* handle);

static fl_io_error_t select_read_file(fl_io_context_t* ctx,
                                    fl_io_operation_t* op);
static fl_io_error_t select_write_file(fl_io_context_t* ctx,
                                     fl_io_operation_t* op);
static fl_io_error_t select_accept(fl_io_context_t* ctx,
                                 fl_io_operation_t* op);
static fl_io_error_t select_connect(fl_io_context_t* ctx,
                                  fl_io_operation_t* op);
static fl_io_error_t select_send(fl_io_context_t* ctx,
                               fl_io_operation_t* op);
static fl_io_error_t select_send_to(fl_io_context_t* ctx,
                                  fl_io_operation_t* op);
static fl_io_error_t select_recv(fl_io_context_t* ctx,
                               fl_io_operation_t* op);
static fl_io_error_t select_recv_from(fl_io_context_t* ctx,
                                    fl_io_operation_t* op);
static fl_io_error_t select_disconnect(fl_io_context_t* ctx,
                                     fl_io_operation_t* op);
static fl_io_error_t select_timeout(fl_io_context_t* ctx,
                                  fl_io_operation_t* op);

typedef struct
{
  int select_handle;
} select_backend_data_t;

typedef struct
{
  fl_io_operation_t* op;
} select_op_user_data_t;

static const struct fl_io_backend_vtable select_vtable = {
  .init = select_init,
  .submit = select_submit,
  .poll = select_poll,
  .cancel = select_cancel,
  .destroy = select_destroy,
  .associate = select_associate};

static fl_io_error_t select_init(fl_io_context_t* ctx)
{
  select_backend_data_t* data =
    (select_backend_data_t*)calloc(1, sizeof(*data));
  if (data == NULL)
    return FL_IO_E_UNKNOWN;

  return FL_IO_E_UNKNOWN;
}

static fl_io_error_t select_submit(fl_io_context_t* ctx,
                          fl_io_operation_t* op)
{
  fl_io_error_t res = 0;
  switch (op->type)
  {
    case FL_IO_OP_READ:
      res = select_read_file(ctx, op);
      break;
    case FL_IO_OP_WRITE:
      res = select_write_file(ctx, op);
      break;
    case FL_IO_OP_ACCEPT:
      res = select_accept(ctx, op);
      break;
    case FL_IO_OP_CONNECT:
      res = select_connect(ctx, op);
      break;
    case FL_IO_OP_SEND:
      res = select_send(ctx, op);
      break;
    case FL_IO_OP_SEND_TO:
      res = select_send_to(ctx, op);
      break;
    case FL_IO_OP_RECV:
      res = select_recv(ctx, op);
      break;
    case FL_IO_OP_RECV_FROM:
      res = select_recv_from(ctx, op);
      break;
    case FL_IO_OP_DISCONNECT:
      res = select_disconnect(ctx, op);
      break;
    case FL_IO_OP_TIMEOUT:
      res = select_timeout(ctx, op);
      break;
    default:
      res = FL_IO_E_OPERATION_NOT_SUPPORTED;
      break;
  }

  return res;
}

static fl_io_error_t select_poll(fl_io_context_t* ctx,
                        fl_io_completion_t* completions,
                        size_t capacity, int timeout_ms,
                        int* n_completions)
{
  return FL_IO_E_UNKNOWN;
}

static fl_io_error_t select_cancel(fl_io_context_t* ctx,
                          fl_io_operation_t* op)
{

  return FL_IO_E_UNKNOWN;
}

static fl_io_error_t select_destroy(fl_io_context_t* ctx)
{
  return FL_IO_E_UNKNOWN;
}

static fl_io_error_t select_associate(fl_io_context_t* ctx,
                                    void* handle)
{
  return FL_IO_E_UNKNOWN;
}

const struct fl_io_backend_vtable* fl_backend_select(void)
{
  return &select_vtable;
}

static fl_io_error_t select_read_file(fl_io_context_t* ctx,
                                    fl_io_operation_t* op)
{
  return FL_IO_E_UNKNOWN;
}

static fl_io_error_t select_write_file(fl_io_context_t* ctx,
                                     fl_io_operation_t* op)
{
  return FL_IO_E_UNKNOWN;
}
static fl_io_error_t select_accept(fl_io_context_t* ctx,
                                 fl_io_operation_t* op)
{
  return FL_IO_E_UNKNOWN;
}

static fl_io_error_t select_connect(fl_io_context_t* ctx,
                                  fl_io_operation_t* op)
{
  return FL_IO_E_UNKNOWN;
}

static fl_io_error_t select_send(fl_io_context_t* ctx,
                               fl_io_operation_t* op)
{
  return FL_IO_E_UNKNOWN;
}

static fl_io_error_t select_send_to(fl_io_context_t* ctx,
                                  fl_io_operation_t* op)
{
  return FL_IO_E_UNKNOWN;
}

static fl_io_error_t select_recv(fl_io_context_t* ctx,
                               fl_io_operation_t* op)
{
  return FL_IO_E_UNKNOWN;
}

static fl_io_error_t select_recv_from(fl_io_context_t* ctx,
                                    fl_io_operation_t* op)
{
  return FL_IO_E_UNKNOWN;
}

static fl_io_error_t select_disconnect(fl_io_context_t* ctx,
                                     fl_io_operation_t* op)
{
  return FL_IO_E_UNKNOWN;
}

static fl_io_error_t select_timeout(fl_io_context_t* ctx,
                                  fl_io_operation_t* op)
{
  return FL_IO_E_UNKNOWN;
}
