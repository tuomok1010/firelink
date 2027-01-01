#ifndef FL_IO_OPERATION_H
#define FL_IO_OPERATION_H

#include "io_socket/io_socket.h"
#include <stdint.h>

#if defined(__linux__)
#include <stddef.h> // For size_t type
#endif

#ifdef __cplusplus
extern "C"
{
#endif

  typedef enum
  {
    // Files
    FL_IO_OP_READ,
    FL_IO_OP_WRITE,

    // Sockets
    FL_IO_OP_ACCEPT,
    FL_IO_OP_CONNECT,
    FL_IO_OP_SEND,
    FL_IO_OP_SEND_TO,
    FL_IO_OP_RECV,
    FL_IO_OP_RECV_FROM,
    FL_IO_OP_DISCONNECT,

    // Timers
    FL_IO_OP_TIMEOUT
  } fl_io_op_type_t;

  typedef struct
  {
    fl_io_op_type_t type;
    void* handle;
    void* user_data;

    union
    {
      struct
      {
        void* buffer;
        size_t size;
        uint64_t offset;
      } file;

      struct
      {
        void* buffer;
        size_t size;
      } stream;

      struct
      {
        void* buffer;
        size_t size;
        fl_socket_address_t address;
      } datagram;

      struct
      {
        fl_socket_address_t address;
      } connect;

      // TODO: union for accept? for example for data transfer
      // buffer + size on accept??

    } data;

  } fl_io_operation_t;

#ifdef __cplusplus
}
#endif

#endif
