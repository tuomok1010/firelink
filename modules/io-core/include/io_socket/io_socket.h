#ifndef FL_SOCKET_H
#define FL_SOCKET_H

#include "io_error/io_error.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

#define FL_INVALID_SOCKET ((fl_io_socket_t)UINTPTR_MAX)

  typedef uintptr_t fl_socket_t;

  typedef enum
  {
    FL_IO_AF_UNKNOWN = -1,
    FL_IO_AF_UNSPEC,
    FL_IO_AF_INET,
    FL_IO_AF_INET6
  } fl_address_family_t;

  typedef enum
  {
    FL_IO_SOCK_TYPE_UNKNOWN = -1,
    FL_IO_SOCK_TYPE_STREAM,
    FL_IO_SOCK_TYPE_DGRAM,
    FL_IO_SOCK_TYPE_RAW
  } fl_socket_type_t;

  typedef enum
  {
    FL_IO_PROTO_UNKNOWN = -1,
    FL_IO_PROTO_DEFAULT,
    FL_IO_PROTO_ICMP,
    FL_IO_PROTO_ICMPV6,
    FL_IO_PROTO_TCP,
    FL_IO_PROTO_UDP,
  } fl_protocol_t;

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
