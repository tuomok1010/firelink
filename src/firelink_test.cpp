#include "../include/firelink/firelink_test.hpp"
#include "io_core_test.h"
#include <stdio.h>

void firelink_test()
{
  fprintf(stdout, "hello from firelink_test()\n");
  io_core_test();
}
