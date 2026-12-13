#ifdef _WIN32
#include "iocp_core.h"

static const struct fl_io_backend_vtable iocp_vtable = {
  .init = iocp_init,
  .submit = iocp_submit,
  .poll = iocp_poll,
  .cancel = iocp_cancel,
  .destroy = iocp_destroy,
};

int iocp_init(fl_io_context_t* ctx)
{
  return 0;
}

int iocp_submit(fl_io_context_t* ctx, fl_io_operation_t* op)
{
  return 0;
}

int iocp_poll(fl_io_context_t* ctx,
              fl_io_completion_t* completions, size_t capacity,
              int timeout_ms)
{
  return 0;
}

int iocp_cancel(fl_io_context_t* ctx, fl_io_operation_t* op)
{
  return 0;
}

void iocp_destroy(fl_io_context_t* ctx)
{
  return;
}

const struct fl_io_backend_vtable* fl_backend_iocp(void)
{
  return &iocp_vtable;
}
#endif
