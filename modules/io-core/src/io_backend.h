#ifndef FL_IO_BACKEND_H
#define FL_IO_BACKEND_H

#ifdef __cplusplus
extern "C"
{
#endif

#include "../include/io_core.h"

  struct fl_io_backend_vtable
  {
    int (*init)(fl_io_context_t* ctx);
    int (*submit)(fl_io_context_t* ctx, fl_io_operation_t* op);
    int (*poll)(fl_io_context_t* ctx,
                fl_io_completion_t* completions,
                size_t capacity, int timeout_ms);
    int (*cancel)(fl_io_context_t* ctx, fl_io_operation_t* op);
    void (*destroy)(fl_io_context_t* ctx);
  };

  struct fl_io_context
  {
    const struct fl_io_backend_vtable* vtable;
    void* backend_data;
    int initialized;
    fl_io_backend_t backend;
  };

#ifdef __cplusplus
}
#endif

#endif
