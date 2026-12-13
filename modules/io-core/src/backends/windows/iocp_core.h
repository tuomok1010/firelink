#ifndef FL_IOCP_CORE_H
#define FL_IOCP_CORE_H

#include "../../io_backend.h"

#ifdef __cplusplus
extern "C"
{
#endif

  static int iocp_init(fl_io_context_t* ctx);
  static int iocp_submit(fl_io_context_t* ctx,
                         fl_io_operation_t* op);
  static int iocp_poll(fl_io_context_t* ctx,
                       fl_io_completion_t* completions,
                       size_t capacity, int timeout_ms);
  static int iocp_cancel(fl_io_context_t* ctx,
                         fl_io_operation_t* op);
  static void iocp_destroy(fl_io_context_t* ctx);

  const struct fl_io_backend_vtable* fl_backend_iocp(void);

#ifdef __cplusplus
}
#endif
#endif
