#include "../include/firelink/firelink_test.hpp"
#include <stdio.h>
#include "io_core/io_core.h"

void firelink_test()
{
  fprintf(stdout, "hello from firelink_test()\n");
}

void io_create_test()
{
  io_create(FL_IO_BACKEND_IOCP);
}
