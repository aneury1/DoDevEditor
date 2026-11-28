#include <dodev/v2/Host.h>
#include <dodev/v2/Utf8Path.h>

#include <iostream>
int main(int argc, char** argv) {
  if (argc != 3) {
    std::cerr << "Usage: dodev-v2-inspect <storage-directory> <plugin.json>\n";
    return 2;
  }
  dodev::v2::Host host(dodev::v2::pathFromUtf8(argv[1]));
  std::string err;
  if (!host.load(dodev::v2::pathFromUtf8(argv[2]), err)) {
    std::cerr << err << '\n';
    return 1;
  }
  for (auto& x : host.commands())
    std::cout << x.first << " | " << x.second.title << '\n';
  for (auto& x : host.settings())
    std::cout << x.owner << "/" << x.id << " = " << x.value << '\n';
  for (auto& x : host.views())
    std::cout << "Workspace: " << x.second.title << '\n';
  return 0;
}
