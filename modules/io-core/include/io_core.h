#ifndef FL_IO_CORE_H
#define FL_IO_CORE_H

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
    IO_OP_READ,
    IO_OP_WRITE,
    IO_OP_ACCEPT,
    IO_OP_CONNECT,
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
  void io_shutdown(fl_io_context_t* ctx);
  void io_destroy(fl_io_context_t* ctx);

  /* Operations */
  int io_submit(fl_io_context_t* ctx, fl_io_operation_t* op);

  /* Completions */
  int io_poll(fl_io_context_t* ctx, fl_io_completion_t* completions,
              size_t capacity, int timeout_ms);

  /* Cancellation */
  int io_cancel(fl_io_context_t* ctx, fl_io_operation_t* op);

#ifdef __cplusplus
}
#endif

#endif
