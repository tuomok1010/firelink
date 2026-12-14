#ifndef FL_IO_URING_CORE_H
#define FL_IO_URING_CORE_H

#include "../../io_backend.h"

#ifdef __cplusplus
extern "C"
{
#endif

  static int io_uring_init(fl_io_context_t* ctx);
  static int io_uring_submit(fl_io_context_t* ctx,
                         fl_io_operation_t* op);
  static int io_uring_poll(fl_io_context_t* ctx,
                       fl_io_completion_t* completions,
                       size_t capacity, int timeout_ms);
  static int io_uring_cancel(fl_io_context_t* ctx,
                         fl_io_operation_t* op);
  static void io_uring_destroy(fl_io_context_t* ctx);

  const struct fl_io_backend_vtable* fl_backend_io_uring(void);

#ifdef __cplusplus
}
#endif
#endif
