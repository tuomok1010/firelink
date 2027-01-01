#include "io_error/io_error.h"
#include "io_socket/io_socket.h"
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <WinSock2.h>
#include <WS2tcpip.h>
#include <MSWSock.h>
#include <Windows.h>

#include "ws_socket.h"
#include "../../error/io_error_internal.h"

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

fl_address_family_t map_af_from_native(int af)
{
  switch (af)
  {
    case AF_INET:
      return FL_IO_AF_INET;
    case AF_INET6:
      return FL_IO_AF_INET6;
    case AF_UNSPEC:
      return FL_IO_AF_UNSPEC;
    default:
      return FL_IO_AF_UNKNOWN;
  }
}

fl_socket_type_t map_sock_type_from_native(int type)
{
  switch (type)
  {
    case SOCK_STREAM:
      return FL_IO_SOCK_TYPE_STREAM;
    case SOCK_DGRAM:
      return FL_IO_SOCK_TYPE_DGRAM;
    case SOCK_RAW:
      return FL_IO_SOCK_TYPE_RAW;
    default:
      return FL_IO_SOCK_TYPE_UNKNOWN;
  }
}

fl_protocol_t map_protocol_from_native(int proto)
{
  switch (proto)
  {
    case 0:
      return FL_IO_PROTO_DEFAULT;
    case IPPROTO_ICMP:
      return FL_IO_PROTO_ICMP;
    case IPPROTO_ICMPV6:
      return FL_IO_PROTO_ICMPV6;
    case IPPROTO_TCP:
      return FL_IO_PROTO_TCP;
    case IPPROTO_UDP:
      return FL_IO_PROTO_UDP;
    default:
      return FL_IO_PROTO_UNKNOWN;
  }
}

int map_af_to_native(fl_address_family_t af)
{
  switch (af)
  {
    case FL_IO_AF_INET:
      return AF_INET;
    case FL_IO_AF_INET6:
      return AF_INET6;
    case FL_IO_AF_UNSPEC:
      return AF_UNSPEC;
    case FL_IO_AF_UNKNOWN:
    default:
      return -1;
  }
}

int map_sock_type_to_native(fl_socket_type_t type)
{
  switch (type)
  {
    case FL_IO_SOCK_TYPE_STREAM:
      return SOCK_STREAM;
    case FL_IO_SOCK_TYPE_DGRAM:
      return SOCK_DGRAM;
    case FL_IO_SOCK_TYPE_RAW:
      return SOCK_RAW;
    case FL_IO_SOCK_TYPE_UNKNOWN:
    default:
      return -1;
  }
}

int map_protocol_to_native(fl_protocol_t proto)
{
  switch (proto)
  {
    case FL_IO_PROTO_DEFAULT:
      return 0;
    case FL_IO_PROTO_ICMP:
      return IPPROTO_ICMP;
    case FL_IO_PROTO_ICMPV6:
      return IPPROTO_ICMPV6;
    case FL_IO_PROTO_TCP:
      return IPPROTO_TCP;
    case FL_IO_PROTO_UDP:
      return IPPROTO_UDP;
    case FL_IO_PROTO_UNKNOWN:
    default:
      return -1;
  }
}

fl_io_error_t address_to_native(const fl_socket_address_t* src,
                                struct sockaddr_storage* dst,
                                socklen_t* dst_len)
{
  memset(dst, 0, sizeof(*dst));

  switch (src->family)
  {
    case FL_IO_AF_INET:
    {
      struct sockaddr_in* addr = (struct sockaddr_in*)dst;

      addr->sin_family = AF_INET;
      addr->sin_port = htons(src->port);
      memcpy(&addr->sin_addr, src->ip.ipv4, 4);
      *dst_len = sizeof(*addr);
      return FL_IO_E_NONE;
    }

    case FL_IO_AF_INET6:
    {
      struct sockaddr_in6* addr = (struct sockaddr_in6*)dst;
      addr->sin6_family = AF_INET6;
      addr->sin6_port = htons(src->port);
      memcpy(&addr->sin6_addr, src->ip.ipv6, 16);
      *dst_len = sizeof(*addr);
      return FL_IO_E_NONE;
    }

    default:
      return FL_IO_E_ADDRESS_FAMILY_NOT_SUPPORTED;
  }
}

fl_io_error_t
address_from_native(const struct sockaddr_storage* src,
                    fl_socket_address_t* dst)
{
  if (src == NULL || dst == NULL)
    return FL_IO_E_INVALID_ARGUMENT;

  memset(dst, 0, sizeof(*dst));

  switch (src->ss_family)
  {
    case AF_INET:
    {
      const struct sockaddr_in* addr =
        (const struct sockaddr_in*)src;

      dst->family = FL_IO_AF_INET;
      dst->port = ntohs(addr->sin_port);

      memcpy(dst->ip.ipv4, &addr->sin_addr,
             sizeof(dst->ip.ipv4));

      return FL_IO_E_NONE;
    }

    case AF_INET6:
    {
      const struct sockaddr_in6* addr =
        (const struct sockaddr_in6*)src;

      dst->family = FL_IO_AF_INET6;
      dst->port = ntohs(addr->sin6_port);

      memcpy(dst->ip.ipv6, &addr->sin6_addr,
             sizeof(dst->ip.ipv6));

      return FL_IO_E_NONE;
    }

    default:
      return FL_IO_E_ADDRESS_FAMILY_NOT_SUPPORTED;
  }
}

#endif
