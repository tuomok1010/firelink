#ifndef FL_SOCKET_H
#define FL_SOCKET_H

#include "io_error.h"
#include "io_types.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

  fl_io_error_t fl_socket_create(fl_socket_t* socket,
                                 fl_address_family_t family,
                                 fl_socket_type_t type,
                                 fl_protocol_t protocol);

  fl_io_error_t
  fl_socket_bind(fl_socket_t socket,
                 const fl_socket_address_t* address);

  fl_io_error_t fl_socket_listen(fl_socket_t socket,
                                 int backlog);

  fl_io_error_t fl_socket_close(fl_socket_t socket);

#ifdef __cplusplus
}
#endif

#endif
