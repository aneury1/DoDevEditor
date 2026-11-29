#include <dodev/v2/Discovery.h>
#include <fstream>
#include <iostream>
namespace fs = std::filesystem;
int main(int argc, char **argv) {
  if (argc != 2)
    return 2;
  fs::path root = argv[1];
  fs::remove_all(root);
  fs::create_directories(root / "present");
  fs::create_directories(root / "missing");
#ifdef _WIN32
  const char *platform = "windows";
  const char *library = "plugin.dll";
#elif __APPLE__
  const char *platform = "macos";
  const char *library = "plugin.dylib";
#else
  const char *platform = "linux";
  const char *library = "plugin.so";
#endif
  for (auto name : {"present", "missing"})
    std::ofstream(root / name / "plugin.json")
        << "{\"id\":\"" << name << "\",\"sdkVersion\":2,\"entry\":{\""
        << platform << "\":\"" << library << "\"}}";
  std::ofstream(root / "present" / library) << "test placeholder";
  auto found = dodev::v2::discoverPlugins({root, root});
  fs::remove_all(root);
  if (found.size() != 1 || found.front().id != "present") {
    std::cerr
        << "Discovery should only list manifests with existing library files\n";
    return 1;
  }
  return 0;
}
