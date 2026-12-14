#if defined(__linux__)
#include "io_uring_core.h"

static const struct fl_io_backend_vtable io_uring_vtable = {
  .init = io_uring_init,
  .submit = io_uring_submit,
  .poll = io_uring_poll,
  .cancel = io_uring_cancel,
  .destroy = io_uring_destroy,
};

int io_uring_init(fl_io_context_t* ctx)
{
  return -1;
}

int io_uring_submit(fl_io_context_t* ctx, fl_io_operation_t* op)
{
  return -1;
}

int io_uring_poll(fl_io_context_t* ctx,
              fl_io_completion_t* completions, size_t capacity,
              int timeout_ms)
{
  return -1;
}

int io_uring_cancel(fl_io_context_t* ctx, fl_io_operation_t* op)
{
  return -1;
}

void io_uring_destroy(fl_io_context_t* ctx)
{
  return;
}

const struct fl_io_backend_vtable* fl_backend_io_uring(void)
{
  return &io_uring_vtable;
}
#endif
