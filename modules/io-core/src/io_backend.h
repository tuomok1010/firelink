#ifndef FL_IO_BACKEND_H
#define FL_IO_BACKEND_H

#ifdef __cplusplus
extern "C"
{
#endif

#include "../include/io_core/io_core.h"

  struct fl_io_backend_vtable
  {
    fl_io_error_t (*init)(fl_io_context_t* ctx);
    fl_io_error_t (*submit)(fl_io_context_t* ctx,
                            fl_io_operation_t* op);
    fl_io_error_t (*poll)(fl_io_context_t* ctx,
                          fl_io_completion_t* completions,
                          size_t capacity, int timeout_ms,
                          int* n_completions);
    fl_io_error_t (*cancel)(fl_io_context_t* ctx,
                            fl_io_operation_t* op);
    fl_io_error_t (*destroy)(fl_io_context_t* ctx);
    fl_io_error_t (*associate)(fl_io_context_t* ctx,
                               void* handle);
  };

  struct fl_io_context
  {
    const struct fl_io_backend_vtable* vtable;
    void* backend_data;
    int initialized;
    fl_io_backend_t backend;
  };

  fl_io_error_t map_error(int internal_error);

#ifdef __cplusplus
}
#endif

#endif
