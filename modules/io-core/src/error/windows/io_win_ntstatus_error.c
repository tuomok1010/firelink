#include "../io_error_internal.h"

#ifdef _WIN32
#include <Windows.h>
#include <winternl.h>

fl_io_error_t map_win_ntstatus(int internal_error)
{
  return map_win_sys_error(RtlNtStatusToDosError(internal_error));
}

#endif
