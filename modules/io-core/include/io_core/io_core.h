#ifndef FL_IO_CORE_H
#define FL_IO_CORE_H

#include <stdint.h>
#if defined(__linux__)
#include <stddef.h> // For size_t type
#endif

#include "io_error.h"

#ifdef __cplusplus
extern "C"
{
#endif

  typedef struct fl_io_context fl_io_context_t;

  typedef enum
  {
    FL_IO_BACKEND_DEFAULT,
    FL_IO_BACKEND_IOCP,
    FL_IO_BACKEND_IO_URING,
    FL_IO_BACKEND_SELECT
  } fl_io_backend_t;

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

  typedef enum
  {
    FL_IO_AF_INET,
    FL_IO_AF_INET6
  } fl_address_family_t;

  typedef struct
  {
    fl_address_family_t family;
    uint16_t port;

    union
    {
      uint8_t ipv4[4];
      uint8_t ipv6[16];
    } ip;

  } fl_socket_address_t;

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

  /* Lifecycle */
  fl_io_context_t* io_create(fl_io_backend_t backend);
  fl_io_error_t io_shutdown(fl_io_context_t* ctx);
  fl_io_error_t io_destroy(fl_io_context_t* ctx);

  /* Operations */
  fl_io_error_t io_submit(fl_io_context_t* ctx,
                          fl_io_operation_t* op);

  /* Completions */
  fl_io_error_t io_poll(fl_io_context_t* ctx,
                        fl_io_completion_t* completions,
                        size_t capacity, int timeout_ms,
                        int* n_completions);

  /* Cancellation */
  fl_io_error_t io_cancel(fl_io_context_t* ctx,
                          fl_io_operation_t* op);

  /* Auxiliary */
  fl_io_error_t io_associate(fl_io_context_t* ctx,
                             void* handle);

#ifdef __cplusplus
}
#endif

#endif
