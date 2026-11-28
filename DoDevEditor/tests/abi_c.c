#include <dodev/abi/PluginABI.h>
int main(void) {
  Dodev2Host host = {0};
  host.abi = DODEV2_ABI;
  host.size = sizeof host;
  return host.abi == 2 ? 0 : 1;
}
