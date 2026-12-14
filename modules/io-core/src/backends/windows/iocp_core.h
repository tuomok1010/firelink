#ifndef FL_IOCP_CORE_H
#define FL_IOCP_CORE_H

#include "../../io_backend.h"

#ifdef __cplusplus
extern "C"
{
#endif

  static fl_io_error_t iocp_init(fl_io_context_t* ctx);
  static fl_io_error_t iocp_submit(fl_io_context_t* ctx,
                                   fl_io_operation_t* op);
  static fl_io_error_t
  iocp_poll(fl_io_context_t* ctx,
            fl_io_completion_t* completions, size_t capacity,
            int timeout_ms);
  static fl_io_error_t iocp_cancel(fl_io_context_t* ctx,
                                   fl_io_operation_t* op);
  static fl_io_error_t iocp_destroy(fl_io_context_t* ctx);

  static fl_io_error_t iocp_associate(fl_io_context_t* ctx,
                                      void* handle);

  const struct fl_io_backend_vtable* fl_backend_iocp(void);

  static fl_io_error_t iocp_read_file(fl_io_context_t* ctx,
                                      fl_io_operation_t* op);
  static fl_io_error_t iocp_write_file(fl_io_context_t* ctx,
                                       fl_io_operation_t* op);
  static fl_io_error_t iocp_accept(fl_io_context_t* ctx,
                                   fl_io_operation_t* op);
  static fl_io_error_t iocp_connect(fl_io_context_t* ctx,
                                    fl_io_operation_t* op);
  static fl_io_error_t iocp_send(fl_io_context_t* ctx,
                                 fl_io_operation_t* op);
  static fl_io_error_t iocp_send_to(fl_io_context_t* ctx,
                                    fl_io_operation_t* op);
  static fl_io_error_t iocp_recv(fl_io_context_t* ctx,
                                 fl_io_operation_t* op);
  static fl_io_error_t iocp_recv_from(fl_io_context_t* ctx,
                                      fl_io_operation_t* op);
  static fl_io_error_t iocp_disconnect(fl_io_context_t* ctx,
                                       fl_io_operation_t* op);
  static fl_io_error_t iocp_timeout(fl_io_context_t* ctx,
                                    fl_io_operation_t* op);

#ifdef __cplusplus
}
#endif
#endif
