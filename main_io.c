#include "C6748.h"
#include "ADAcquisition.h"
int main(void)

{
  C6748_init();
  init_ddr2();
  ADAcquisition();
}
