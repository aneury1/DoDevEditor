#include <algorithm>
#include <dodev/settings/Json.h>
#include <dodev/v2/Discovery.h>
#include <dodev/v2/Utf8Path.h>
#include <fstream>
#include <set>
#include <sstream>
namespace dodev::v2 {
std::vector<PluginCandidate>
discoverPlugins(const std::vector<std::filesystem::path> &roots) {
  namespace fs = std::filesystem;
  std::vector<PluginCandidate> result;
  std::set<fs::path> seen;
  auto inspect = [&](const fs::path &p) {
    std::error_code ec;
    if (!fs::is_regular_file(p, ec))
      return;
    auto canonical = fs::canonical(p, ec);
    if (ec || !seen.insert(canonical).second)
      return;
    std::ifstream f(p);
    std::ostringstream s;
    s << f.rdbuf();
    dodev::Json j;
    if (!dodev::Json::parse(s.str(), j) || j["sdkVersion"].integer() != 2)
      return;
    auto id = j["id"].string();
    if (id.empty())
      return;
#ifdef _WIN32
    auto library = j["entry"]["windows"].string();
#elif __APPLE__
    auto library = j["entry"]["macos"].string();
#else
    auto library = j["entry"]["linux"].string();
#endif
    if (library.empty() || library == "." || library == ".." ||
        library.find_first_of("/\\") != std::string::npos ||
        !fs::is_regular_file(canonical.parent_path() / pathFromUtf8(library),
                             ec))
      return;
    result.push_back({id, j["name"].string(id), canonical});
  };
  for (auto &root : roots) {
    inspect(root / "plugin.json");
    std::error_code ec;
    for (fs::directory_iterator
             i(root, fs::directory_options::skip_permission_denied, ec),
         end;
         !ec && i != end; i.increment(ec)) {
      if (i->is_directory(ec))
        inspect(i->path() / "plugin.json");
    }
  }
  std::sort(result.begin(), result.end(), [](auto &a, auto &b) {
    return a.id < b.id || (a.id == b.id && a.manifest < b.manifest);
  });
  return result;
}
} // namespace dodev::v2
