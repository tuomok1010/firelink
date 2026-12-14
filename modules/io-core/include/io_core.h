#ifndef FL_IO_CORE_H
#define FL_IO_CORE_H
#include "io_error.h"

#ifdef __cplusplus
extern "C"
{
#endif

  typedef struct fl_io_context fl_io_context_t;

  typedef enum
  {
    IO_BACKEND_DEFAULT,
    IO_BACKEND_IOCP,
    IO_BACKEND_IO_URING,
    IO_BACKEND_SELECT
  } fl_io_backend_t;

  typedef enum
  {
    // Files
    IO_OP_READ,
    IO_OP_WRITE,

    // Sockets
    IO_OP_ACCEPT,
    IO_OP_CONNECT,
    IO_OP_SEND,
    IO_OP_SEND_TO,
    IO_OP_RECV,
    IO_OP_RECV_FROM,
    IO_OP_DISCONNECT,

    // Timers
    IO_OP_TIMEOUT
  } fl_io_op_type_t;

  typedef struct
  {
    fl_io_op_type_t type;
    void* handle;
    void* buffer;
    size_t size;
    void* user_data;
  } fl_io_operation_t;

  typedef struct
  {
    fl_io_operation_t* operation;
    void* user_data;
    int result;
    size_t bytes_transferred;
  } fl_io_completion_t;

  /* Lifecycle */
  fl_io_context_t* io_create(fl_io_backend_t backend);
  fl_io_error_t io_shutdown(fl_io_context_t* ctx);
  fl_io_error_t io_destroy(fl_io_context_t* ctx);

  /* Operations */
  fl_io_error_t io_submit(fl_io_context_t* ctx, fl_io_operation_t* op);

  /* Completions */
  fl_io_error_t io_poll(fl_io_context_t* ctx, fl_io_completion_t* completions,
              size_t capacity, int timeout_ms);

  /* Cancellation */
  fl_io_error_t io_cancel(fl_io_context_t* ctx, fl_io_operation_t* op);

  /* Auxiliary */
  fl_io_error_t io_associate(fl_io_context_t* ctx, void* handle);

#ifdef __cplusplus
}
#endif

#endif
