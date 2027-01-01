#ifndef FL_IO_UTIL_INTERNAL_H
#define FL_IO_UTIL_INTERNAL_H

#include "io_core/io_error.h"
#include "io_core/io_types.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <WinSock2.h>
#include <WS2tcpip.h>
#endif

#ifdef __cplusplus
extern "C"
{
#endif

  struct sockaddr_storage;

  fl_address_family_t map_af_from_native(int af);
  fl_socket_type_t map_sock_type_from_native(int type);
  fl_protocol_t map_protocol_from_native(int proto);

  int map_af_to_native(fl_address_family_t af);
  int map_sock_type_to_native(fl_socket_type_t type);
  int map_protocol_to_native(fl_protocol_t proto);

  fl_io_error_t
  address_to_native(const fl_socket_address_t* src,
                    struct sockaddr_storage* dst,
                    socklen_t* dst_len);
  fl_io_error_t
  address_from_native(const struct sockaddr_storage* src,
                      fl_socket_address_t* dst);

#ifdef __cplusplus
}
#endif

#endif
