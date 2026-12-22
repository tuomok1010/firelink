#ifndef FL_IO_BACKEND_ERROR_H
#define FL_IO_BACKEND_ERROR_H

#include "../include/io_core/io_error.h"

#ifdef __cplusplus
extern "C"
{
#endif

#ifdef _WIN32
  fl_io_error_t map_win_sys_error(unsigned int internal_error);
  fl_io_error_t map_win_ntstatus(int internal_error);
  fl_io_error_t map_winsock_error(unsigned int internal_error);
#elif defined(__linux__)
  fl_io_error_t map_errno(unsigned int internal_error);
#endif

#ifdef __cplusplus
}
#endif

#endif
