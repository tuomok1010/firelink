#ifndef FL_IO_WS_SOCKET_H
#define FL_IO_WS_SOCKET_H

#include "io_socket/io_socket.h"

#ifdef __cplusplus
extern "C"
{
#endif

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <WinSock2.h>
#include <WS2tcpip.h>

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

#endif

#ifdef __cplusplus
}
#endif

#endif
