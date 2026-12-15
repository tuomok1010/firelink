#include "../include/io_core/io_core.h"

#ifdef _WIN32
#include "backends/windows/iocp_core.h"
#elif defined(__linux__)
#include "backends/linux/io_uring_core.h"
#endif
#include "backends/portable/select_core.h"

#include <string.h>
#include <stdlib.h>

fl_io_context_t* io_create(fl_io_backend_t backend)
{
  fl_io_context_t* ctx = calloc(1, sizeof(*ctx));
  if (!ctx)
    return NULL;

#ifdef _WIN32
  if (backend == FL_IO_BACKEND_IOCP ||
      backend == FL_IO_BACKEND_DEFAULT)
    ctx->vtable = fl_backend_iocp();
#elif defined(__linux__)
  if (backend == IO_BACKEND_IO_URING ||
      backend == IO_BACKEND_DEFAULT)
    ctx->vtable = fl_backend_io_uring();
#else
  if (backend == IO_BACKEND_SELECT ||
      backend == IO_BACKEND_DEFAULT)
    ctx->vtable = fl_backend_select();
#endif
  if (backend == FL_IO_BACKEND_SELECT ||
      backend == FL_IO_BACKEND_DEFAULT)
    ctx->vtable = fl_backend_select();

  if (ctx->vtable->init(ctx) != FL_IO_E_NONE)
  {
    free(ctx);
    return NULL;
  }

  ctx->initialized = 1;
  ctx->backend = backend;
  return ctx;
}

fl_io_error_t io_shutdown(fl_io_context_t* ctx)
{
  if (!ctx || !ctx->backend_data)
    return FL_IO_E_INVALID_ARGUMENT;

  return FL_IO_E_UNKNOWN;
}

fl_io_error_t io_destroy(fl_io_context_t* ctx)
{
  if (!ctx || !ctx->backend_data)
    return FL_IO_E_INVALID_ARGUMENT;

  return ctx->vtable->destroy(ctx);
}

fl_io_error_t io_submit(fl_io_context_t* ctx,
                        fl_io_operation_t* op)
{
  if (!ctx || !ctx->backend_data || !op)
    return FL_IO_E_INVALID_ARGUMENT;

  return ctx->vtable->submit(ctx, op);
}

fl_io_error_t io_poll(fl_io_context_t* ctx,
                      fl_io_completion_t* completions,
                      size_t capacity, int timeout_ms,
                      int* n_completions)
{
  if (!ctx || !ctx->backend_data || !completions)
    return FL_IO_E_INVALID_ARGUMENT;

  return ctx->vtable->poll(ctx, completions, capacity,
                           timeout_ms, n_completions);
}

fl_io_error_t io_cancel(fl_io_context_t* ctx,
                        fl_io_operation_t* op)
{
  if (!ctx || !ctx->backend_data || !op)
    return FL_IO_E_INVALID_ARGUMENT;

  return FL_IO_E_UNKNOWN;
}

fl_io_error_t io_associate(fl_io_context_t* ctx, void* handle)
{
  if (!ctx || !ctx->backend_data || !handle)
    return FL_IO_E_INVALID_ARGUMENT;

  return ctx->vtable->associate(ctx, handle);
}
