#ifndef FL_SELECT_CORE_H
#define FL_SELECT_CORE_H

#include "../../io_backend.h"

#ifdef __cplusplus
extern "C"
{
#endif

  static int select_init(fl_io_context_t* ctx);
  static int select_submit(fl_io_context_t* ctx,
                           fl_io_operation_t* op);
  static int select_poll(fl_io_context_t* ctx,
                         fl_io_completion_t* completions,
                         size_t capacity, int timeout_ms);
  static int select_cancel(fl_io_context_t* ctx,
                           fl_io_operation_t* op);
  static void select_destroy(fl_io_context_t* ctx);

  const struct fl_io_backend_vtable* fl_backend_select(void);

#ifdef __cplusplus
}
#endif
#endif
