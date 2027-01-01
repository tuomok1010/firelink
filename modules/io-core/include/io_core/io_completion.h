#ifndef FL_IO_COMPLETION_H
#define FL_IO_COMPLETION_H

#include <stdint.h>
#if defined(__linux__)
#include <stddef.h> // For size_t type
#endif

#include "io_error/io_error.h"
#include "io_operation.h"

#ifdef __cplusplus
extern "C"
{
#endif

  typedef struct
  {
    fl_io_op_type_t type;
    void* user_data;
    fl_io_error_t result;

    union
    {
      struct
      {
        size_t bytes_transferred;
      } file;

      struct
      {
        size_t bytes_transferred;
      } stream;

      struct
      {
        size_t bytes_transferred;
        fl_socket_address_t address;
      } datagram;

      struct
      {
        void* socket;
      } accept;

    } data;

  } fl_io_completion_t;

#ifdef __cplusplus
}
#endif

#endif
