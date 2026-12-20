#include "io_backend.h"
#include <asm-generic/errno-base.h>

#ifdef _WIN32
#include <winerror.h>
#elif defined(__linux__)
#include <sys/socket.h>
#include <errno.h>
#include <netdb.h>
#endif

/*
TODO: Split errors into platform specific mapping functions and
files For example:

io_winsock_error.c --> contains WSAGetLastError() errors mapped
to firelink errors

io_errno.c --> contains errno errors mapped to firelink errors
 */

#ifdef _WIN32
fl_io_error_t map_error(int internal_error)
{
  switch (internal_error)
  {
    case NO_ERROR:
      return FL_IO_E_NONE;
    case WSANOTINITIALISED:
      return FL_IO_E_NOT_INITIALIZED;
    case WSAVERNOTSUPPORTED:
      return FL_IO_E_NOT_SUPPORTED;
    case WSAEPROCLIM:
      return FL_IO_E_PROC_LIMIT_REACHED;

    case WSAEWOULDBLOCK:
      return FL_IO_E_WOULD_BLOCK;
    case WSAEINPROGRESS:
      return FL_IO_E_IN_PROGRESS;
    case WSAEALREADY:
      return FL_IO_E_ALREADY_IN_PROGRESS;

    case WSAENOTSOCK:
      return FL_IO_E_NOT_A_SOCKET;
    case WSAEDESTADDRREQ:
      return FL_IO_E_DESTINATION_ADDRESS_REQUIRED;
    case WSAEMSGSIZE:
      return FL_IO_E_MESSAGE_TOO_LONG;
    case WSAEPROTOTYPE:
      return FL_IO_E_WRONG_PROTOCOL;
    case WSAENOPROTOOPT:
      return FL_IO_E_PROTOCOL_OPTION_UNAVAILABLE;
    case WSAEPROTONOSUPPORT:
      return FL_IO_E_PROTOCOL_NOT_SUPPORTED;
    case WSAESOCKTNOSUPPORT:
      return FL_IO_E_SOCKET_TYPE_NOT_SUPPORTED;
    case WSAEOPNOTSUPP:
      return FL_IO_E_OPERATION_NOT_SUPPORTED;
    case WSAEAFNOSUPPORT:
      return FL_IO_E_ADDRESS_FAMILY_NOT_SUPPORTED;

    case WSAEADDRINUSE:
      return FL_IO_E_ADDRESS_IN_USE;
    case WSAEADDRNOTAVAIL:
      return FL_IO_E_ADDRESS_NOT_AVAILABLE;

    case WSAENETDOWN:
      return FL_IO_E_NETWORK_DOWN;
    case WSAENETUNREACH:
      return FL_IO_E_NETWORK_UNREACHABLE;
    case WSAENETRESET:
      return FL_IO_E_NETWORK_RESET;
    case WSAECONNABORTED:
      return FL_IO_E_CONNECTION_ABORTED;
    case WSAECONNRESET:
      return FL_IO_E_CONNECTION_RESET;
    case WSAENOBUFS:
      return FL_IO_E_NO_BUFFER_SPACE;

    case WSAEISCONN:
      return FL_IO_E_ALREADY_CONNECTED;
    case WSAENOTCONN:
      return FL_IO_E_NOT_CONNECTED;
    case WSAESHUTDOWN:
      return FL_IO_E_SOCKET_SHUTDOWN;

    case WSAETIMEDOUT:
      return FL_IO_E_TIMED_OUT;
    case WSAECONNREFUSED:
      return FL_IO_E_CONNECTION_REFUSED;

    case WSAHOST_NOT_FOUND:
      return FL_IO_E_HOST_NOT_FOUND;
    case WSAEHOSTDOWN:
      return FL_IO_E_HOST_DOWN;
    case WSAEHOSTUNREACH:
      return FL_IO_E_HOST_UNREACHABLE;
    case WSAEINVAL:
      return FL_IO_E_INVALID_ARGUMENT;
    default:
      return FL_IO_E_UNKNOWN;
  }
}
#elif defined(__linux__)
fl_io_error_t map_error(int internal_error)
{
  switch (internal_error)
  {
    case 0:
      return FL_IO_E_NONE;

    case EWOULDBLOCK:
      return FL_IO_E_WOULD_BLOCK;
    case EINPROGRESS:
      return FL_IO_E_IN_PROGRESS;
    case EALREADY:
      return FL_IO_E_ALREADY_IN_PROGRESS;

    case ENOTSOCK:
      return FL_IO_E_NOT_A_SOCKET;
    case EDESTADDRREQ:
      return FL_IO_E_DESTINATION_ADDRESS_REQUIRED;
    case EMSGSIZE:
      return FL_IO_E_MESSAGE_TOO_LONG;
    case EPROTOTYPE:
      return FL_IO_E_WRONG_PROTOCOL;
    case ENOPROTOOPT:
      return FL_IO_E_PROTOCOL_OPTION_UNAVAILABLE;
    case EPROTONOSUPPORT:
      return FL_IO_E_PROTOCOL_NOT_SUPPORTED;
    case ESOCKTNOSUPPORT:
      return FL_IO_E_SOCKET_TYPE_NOT_SUPPORTED;
    case EOPNOTSUPP:
      return FL_IO_E_OPERATION_NOT_SUPPORTED;
    case EAFNOSUPPORT:
      return FL_IO_E_ADDRESS_FAMILY_NOT_SUPPORTED;

    case EADDRINUSE:
      return FL_IO_E_ADDRESS_IN_USE;
    case EADDRNOTAVAIL:
      return FL_IO_E_ADDRESS_NOT_AVAILABLE;

    case ENETDOWN:
      return FL_IO_E_NETWORK_DOWN;
    case ENETUNREACH:
      return FL_IO_E_NETWORK_UNREACHABLE;
    case ENETRESET:
      return FL_IO_E_NETWORK_RESET;
    case ECONNABORTED:
      return FL_IO_E_CONNECTION_ABORTED;
    case ECONNRESET:
      return FL_IO_E_CONNECTION_RESET;
    case ENOBUFS:
      return FL_IO_E_NO_BUFFER_SPACE;

    case EISCONN:
      return FL_IO_E_ALREADY_CONNECTED;
    case ENOTCONN:
      return FL_IO_E_NOT_CONNECTED;
    case ESHUTDOWN:
      return FL_IO_E_SOCKET_SHUTDOWN;

    case ETIMEDOUT:
      return FL_IO_E_TIMED_OUT;
    case ECONNREFUSED:
      return FL_IO_E_CONNECTION_REFUSED;

    case HOST_NOT_FOUND:
      return FL_IO_E_HOST_NOT_FOUND;
    case EHOSTDOWN:
      return FL_IO_E_HOST_DOWN;
    case EHOSTUNREACH:
      return FL_IO_E_HOST_UNREACHABLE;
    case EINVAL:
      return FL_IO_E_INVALID_ARGUMENT;

    default:
      return FL_IO_E_UNKNOWN;
  }
}
#endif
