#include "../io_error_internal.h"

#ifdef _WIN32
#include <winerror.h>

fl_io_error_t map_win_sys_error(unsigned int internal_error)
{
  switch (internal_error)
  {
    // Success
    case ERROR_SUCCESS:
      return FL_IO_E_NONE;

    // General
    case ERROR_INVALID_FUNCTION:
      return FL_IO_E_INVALID_FUNCTION;

    case ERROR_INVALID_PARAMETER:
    case ERROR_INVALID_DATA:
    case ERROR_INVALID_ACCESS:
    case ERROR_BAD_ARGUMENTS:
      return FL_IO_E_INVALID_ARGUMENT;

    case ERROR_NOT_SUPPORTED:
    case ERROR_CALL_NOT_IMPLEMENTED:
      return FL_IO_E_NOT_SUPPORTED;

    case ERROR_ACCESS_DENIED:
    case ERROR_NETWORK_ACCESS_DENIED:
      return FL_IO_E_ACCESS_DENIED;

    case ERROR_NOT_ENOUGH_MEMORY:
    case ERROR_OUTOFMEMORY:
      return FL_IO_E_OUT_OF_MEMORY;

    case ERROR_TOO_MANY_OPEN_FILES:
    case ERROR_NO_PROC_SLOTS:
    case ERROR_TOO_MANY_TCBS:
      return FL_IO_E_RESOURCE_LIMIT_REACHED;

    // Files and paths
    case ERROR_FILE_NOT_FOUND:
      return FL_IO_E_FILE_NOT_FOUND;

    case ERROR_PATH_NOT_FOUND:
    case ERROR_BAD_PATHNAME:
      return FL_IO_E_PATH_NOT_FOUND;

    case ERROR_FILE_EXISTS:
    case ERROR_ALREADY_EXISTS:
      return FL_IO_E_FILE_EXISTS;

    case ERROR_INVALID_HANDLE:
    case ERROR_INVALID_TARGET_HANDLE:
      return FL_IO_E_INVALID_HANDLE;

    case ERROR_INVALID_NAME:
      return FL_IO_E_INVALID_NAME;

    case ERROR_FILENAME_EXCED_RANGE:
    case ERROR_BUFFER_OVERFLOW:
      return FL_IO_E_NAME_TOO_LONG;

    case ERROR_DIR_NOT_EMPTY:
      return FL_IO_E_DIRECTORY_NOT_EMPTY;

    // File and device I/O
    case ERROR_DISK_FULL:
    case ERROR_HANDLE_DISK_FULL:
      return FL_IO_E_DISK_FULL;

    case ERROR_WRITE_PROTECT:
      return FL_IO_E_WRITE_PROTECTED;

    case ERROR_NOT_READY:
      return FL_IO_E_DEVICE_NOT_READY;

    case ERROR_READ_FAULT:
    case ERROR_WRITE_FAULT:
    case ERROR_GEN_FAILURE:
    case ERROR_CRC:
      return FL_IO_E_IO_FAILURE;

    case ERROR_SHARING_VIOLATION:
      return FL_IO_E_SHARING_VIOLATION;

    case ERROR_LOCK_VIOLATION:
    case ERROR_LOCK_FAILED:
      return FL_IO_E_LOCK_VIOLATION;

    case ERROR_INSUFFICIENT_BUFFER:
      return FL_IO_E_BUFFER_TOO_SMALL;

    case ERROR_BROKEN_PIPE:
    case ERROR_PIPE_NOT_CONNECTED:
      return FL_IO_E_BROKEN_PIPE;

    // Operation state
    case WAIT_TIMEOUT:
    case ERROR_SEM_TIMEOUT:
      return FL_IO_E_TIMED_OUT;

    case ERROR_OPERATION_IN_PROGRESS:
      return FL_IO_E_IN_PROGRESS;

    default:
      return FL_IO_E_UNKNOWN;
  }
}

#endif
