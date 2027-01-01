#ifndef FL_IO_URING_CORE_H
#define FL_IO_URING_CORE_H

#include "../io_backend_internal.h"

#ifdef __cplusplus
extern "C"
{
#endif

  const struct fl_io_backend_vtable* fl_backend_io_uring(void);

#ifdef __cplusplus
}
#endif
#endif
