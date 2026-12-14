#include "select_core.h"

static const struct fl_io_backend_vtable select_vtable = {
  .init = select_init,
  .submit = select_submit,
  .poll = select_poll,
  .cancel = select_cancel,
  .destroy = select_destroy,
};

int select_init(fl_io_context_t* ctx)
{
  return -1;
}

int select_submit(fl_io_context_t* ctx, fl_io_operation_t* op)
{
  return -1;
}

int select_poll(fl_io_context_t* ctx,
              fl_io_completion_t* completions, size_t capacity,
              int timeout_ms)
{
  return -1;
}

int select_cancel(fl_io_context_t* ctx, fl_io_operation_t* op)
{
  return -1;
}

void select_destroy(fl_io_context_t* ctx)
{
  return;
}

const struct fl_io_backend_vtable* fl_backend_select(void)
{
  return &select_vtable;
}
