#ifdef _WIN32
#include "io_backend_error.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>

fl_io_error_t map_winsock_error(unsigned int internal_error)
{
  switch (internal_error)
  {
    // General
    case 0:
      return FL_IO_E_NONE;
    case WSA_INVALID_HANDLE:
    case WSAEBADF:
      return FL_IO_E_INVALID_HANDLE;
    case WSA_NOT_ENOUGH_MEMORY:
      return FL_IO_E_OUT_OF_MEMORY;
    case WSA_INVALID_PARAMETER:
    case WSAEINVAL:
    case WSAEFAULT:
      return FL_IO_E_INVALID_ARGUMENT;
    case WSAEACCES:
      return FL_IO_E_ACCESS_DENIED;
    case WSAEMFILE:
      return FL_IO_E_RESOURCE_LIMIT_REACHED;

    // Asynchronous operation state
    case WSA_OPERATION_ABORTED:
      return FL_IO_E_OPERATION_CANCELED;
    case WSA_IO_INCOMPLETE:
    case WSA_IO_PENDING:
    case WSAEINPROGRESS:
      return FL_IO_E_IN_PROGRESS;
    case WSAEALREADY:
      return FL_IO_E_ALREADY_IN_PROGRESS;
    case WSAEWOULDBLOCK:
      return FL_IO_E_WOULD_BLOCK;
    case WSAEINTR:
      return FL_IO_E_INTERRUPTED;
    case WSAETIMEDOUT:
      return FL_IO_E_TIMED_OUT;

    // Socket errors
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
    case WSAEPFNOSUPPORT:
    case WSAEAFNOSUPPORT:
      return FL_IO_E_ADDRESS_FAMILY_NOT_SUPPORTED;

    // Addresses
    case WSAEADDRINUSE:
      return FL_IO_E_ADDRESS_IN_USE;
    case WSAEADDRNOTAVAIL:
      return FL_IO_E_ADDRESS_NOT_AVAILABLE;

    // Network errors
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

    // Connection state
    case WSAEISCONN:
      return FL_IO_E_ALREADY_CONNECTED;
    case WSAENOTCONN:
      return FL_IO_E_NOT_CONNECTED;
    case WSAESHUTDOWN:
      return FL_IO_E_SOCKET_SHUTDOWN;
    case WSAECONNREFUSED:
      return FL_IO_E_CONNECTION_REFUSED;

    // Host errors
    case WSAEHOSTDOWN:
      return FL_IO_E_HOST_DOWN;
    case WSAEHOSTUNREACH:
      return FL_IO_E_HOST_UNREACHABLE;

    // Winsock subsystem
    case WSAEPROCLIM:
      return FL_IO_E_TOO_MANY_PROCESSES;
    case WSASYSNOTREADY:
      return FL_IO_E_NETWORK_SUBSYSTEM_NOT_READY;
    case WSANOTINITIALISED:
      return FL_IO_E_WINSOCK_NOT_INITIALIZED;
    case WSAVERNOTSUPPORTED:
      return FL_IO_E_WINSOCK_VERSION_NOT_SUPPORTED;
    case WSAEDISCON:
      return FL_IO_E_GRACEFUL_SHUTDOWN_IN_PROGRESS;

    // Service providers
    case WSAENOMORE:
      return FL_IO_E_NO_MORE_RESULTS;
    case WSA_E_NO_MORE:
      return FL_IO_E_NO_MORE_RESULTS;
    case WSAEINVALIDPROVIDER:
      return FL_IO_E_INVALID_PROVIDER;
    case WSAEINVALIDPROCTABLE:
      return FL_IO_E_INVALID_PROCEDURE_TABLE;
    case WSAEPROVIDERFAILEDINIT:
      return FL_IO_E_SERVICE_PROVIDER_NOT_FOUND;
    case WSATYPE_NOT_FOUND:
      return FL_IO_E_SERVICE_TYPE_NOT_FOUND;

    // Name resolution
    case WSAHOST_NOT_FOUND:
      return FL_IO_E_HOST_NOT_FOUND;
    case WSATRY_AGAIN:
      return FL_IO_E_TRY_AGAIN;
    case WSANO_RECOVERY:
      return FL_IO_E_NO_RECOVERY;
    case WSANO_DATA:
      return FL_IO_E_NO_DATA;
      
    default:
      return FL_IO_E_UNKNOWN;
  }
}
#endif
