#include "../include/firelink/firelink_test.hpp"
#include "core_test.h"
#include <stdio.h>

void firelink_test()
{
  fprintf(stdout, "hello from firelink_test()\n");
  core_test();
}
