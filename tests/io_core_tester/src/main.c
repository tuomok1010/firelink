#include "basic/test_read_file.h"
#include "basic/test_write_file.h"
#include "basic/test_accept_connect.h"
#include "basic/test_send_recv.h"
#include "basic/test_send_to_recv_from.h"
#include <stdio.h>

int main(void)
{
  int failures = 0;
  failures += test_read_file();
  failures += test_read_file_multiple();
  failures += test_write_file();
  failures += test_write_file_multiple();
  failures += test_write_file_offset();
  failures += test_accept_connect();
  failures += test_send_recv();
  failures += test_send_to_recv_from();

  if (failures == 0)
  {
    printf("ALL TESTS PASSED!\n");
    return 0;
  }

  printf("%d TEST(S) FAILED!\n", failures);
  return 1;
}
