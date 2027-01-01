#include "io_error/io_error.h"

#if defined(__linux__)
#include <errno.h>

fl_io_error_t map_errno(unsigned int internal_error)
{
  switch (internal_error)
  {
    // Success
    case 0:
      return FL_IO_E_NONE;

    // General
    case EINVAL:
    case EFAULT:
      return FL_IO_E_INVALID_ARGUMENT;
    case ENOSYS:
      return FL_IO_E_INVALID_FUNCTION;
    case EACCES:
    case EPERM:
      return FL_IO_E_ACCESS_DENIED;
    case ENOMEM:
      return FL_IO_E_OUT_OF_MEMORY;
    case EMFILE:
    case ENFILE:
      return FL_IO_E_RESOURCE_LIMIT_REACHED;

    // Files and paths
    case ENOENT:
      return FL_IO_E_FILE_NOT_FOUND;
    case EEXIST:
      return FL_IO_E_FILE_EXISTS;
    case EBADF:
      return FL_IO_E_INVALID_HANDLE;
    case ENAMETOOLONG:
      return FL_IO_E_NAME_TOO_LONG;
    case ENOTEMPTY:
      return FL_IO_E_DIRECTORY_NOT_EMPTY;

    // File and device I/O
    case ENOSPC:
      return FL_IO_E_DISK_FULL;
    case EROFS:
      return FL_IO_E_WRITE_PROTECTED;
    case ENODEV:
    case ENXIO:
      return FL_IO_E_DEVICE_NOT_READY;
    case EIO:
      return FL_IO_E_IO_FAILURE;
    case EBUSY:
    case ETXTBSY:
      return FL_IO_E_SHARING_VIOLATION;
    case ENOLCK:
      return FL_IO_E_LOCK_VIOLATION;
    case ENOBUFS:
      return FL_IO_E_NO_BUFFER_SPACE;
    case EPIPE:
      return FL_IO_E_BROKEN_PIPE;

    // Operation state
    case EAGAIN:
      return FL_IO_E_WOULD_BLOCK;
    case EINPROGRESS:
      return FL_IO_E_IN_PROGRESS;
    case EALREADY:
      return FL_IO_E_ALREADY_IN_PROGRESS;
    case ECANCELED:
      return FL_IO_E_OPERATION_CANCELED;
    case EINTR:
      return FL_IO_E_INTERRUPTED;
    case ETIMEDOUT:
    case ETIME:
      return FL_IO_E_TIMED_OUT;

    // Sockets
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
    case EPFNOSUPPORT:
    case EAFNOSUPPORT:
      return FL_IO_E_ADDRESS_FAMILY_NOT_SUPPORTED;

    // Addresses
    case EADDRINUSE:
      return FL_IO_E_ADDRESS_IN_USE;
    case EADDRNOTAVAIL:
      return FL_IO_E_ADDRESS_NOT_AVAILABLE;

    // Network errors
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

    // Connection state
    case EISCONN:
      return FL_IO_E_ALREADY_CONNECTED;
    case ENOTCONN:
      return FL_IO_E_NOT_CONNECTED;
    case ESHUTDOWN:
      return FL_IO_E_SOCKET_SHUTDOWN;
    case ECONNREFUSED:
      return FL_IO_E_CONNECTION_REFUSED;

    // Host errors
    case EHOSTDOWN:
      return FL_IO_E_HOST_DOWN;
    case EHOSTUNREACH:
      return FL_IO_E_HOST_UNREACHABLE;

    // Resource limits
    case EUSERS:
      return FL_IO_E_TOO_MANY_PROCESSES;

    default:
      return FL_IO_E_UNKNOWN;
  }
}

#endif
