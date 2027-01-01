#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <WinSock2.h>
#include <WS2tcpip.h>
#include <MSWSock.h>
#include <Windows.h>

#include "io_core/io_error.h"
#include "io_core/io_socket.h"
#include "../../error/io_error_internal.h"
#include "../../util/io_util_internal.h"

fl_io_error_t fl_socket_create(fl_socket_t* socket,
                               fl_address_family_t family,
                               fl_socket_type_t type,
                               fl_protocol_t protocol)
{
  if (socket == NULL)
    return FL_IO_E_INVALID_ARGUMENT;

  int af_native = map_af_to_native(family);
  int type_native = map_sock_type_to_native(type);
  int proto_native = map_protocol_to_native(protocol);

  if (af_native < 0 || type_native < 0 || proto_native < 0)
    return FL_IO_E_INVALID_ARGUMENT;

  SOCKET s = WSASocket(af_native, type_native, proto_native,
                       NULL, 0, WSA_FLAG_OVERLAPPED);
  if (s == INVALID_SOCKET)
  {
    int err = WSAGetLastError();
    return map_winsock_error(err);
  }

  *socket = (fl_socket_t)s;
  return FL_IO_E_NONE;
}

fl_io_error_t fl_socket_bind(fl_socket_t socket,
                             const fl_socket_address_t* address)
{
  if (address == NULL)
    return FL_IO_E_INVALID_ARGUMENT;

  struct sockaddr_storage addr_native;
  memset(&addr_native, 0, sizeof(addr_native));
  socklen_t addr_len = 0; // Filled by address_to_native

  fl_io_error_t err =
    address_to_native(address, &addr_native, &addr_len);

  if (err != FL_IO_E_NONE)
    return err;

  SOCKET s = (SOCKET)socket;
  int res = bind(s, (PSOCKADDR)&addr_native, addr_len);
  if (res != 0)
  {
    int err = WSAGetLastError();
    return map_winsock_error(err);
  }

  return FL_IO_E_NONE;
}

fl_io_error_t fl_socket_listen(fl_socket_t socket, int backlog)
{
  SOCKET s = (SOCKET)socket;
  int res = listen(s, backlog);
  if (res != 0)
  {
    int err = WSAGetLastError();
    return map_winsock_error(err);
  }

  return FL_IO_E_NONE;
}

fl_io_error_t fl_socket_close(fl_socket_t socket)
{
  SOCKET s = (SOCKET)socket;
  int res = closesocket(s);
  if (res != 0)
  {
    int err = WSAGetLastError();
    return map_winsock_error(err);
  }

  return FL_IO_E_NONE;
}

#endif
