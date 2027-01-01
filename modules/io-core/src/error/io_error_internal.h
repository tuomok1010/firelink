#ifndef FL_IO_ERROR_INTERNAL_H
#define FL_IO_ERROR_INTERNAL_H

#include "io_error/io_error.h"

#ifdef __cplusplus
extern "C"
{
#endif

#ifdef _WIN32
  fl_io_error_t map_win_sys_error(unsigned int internal_error);
  fl_io_error_t map_win_ntstatus(int internal_error);
  fl_io_error_t map_winsock_error(int internal_error);
#elif defined(__linux__)
  fl_io_error_t map_errno(unsigned int internal_error);
#endif

#ifdef __cplusplus
}
#endif

#endif
