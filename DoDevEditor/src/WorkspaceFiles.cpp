#include <algorithm>
#include <dodev/v2/WorkspaceFiles.h>
namespace dodev::v2 {
namespace fs = std::filesystem;
std::vector<WorkspaceEntry> workspaceEntries(const fs::path &root,
                                             const fs::path &directory) {
  std::vector<WorkspaceEntry> result;
  if (root.empty() || directory.empty())
    return result;
  std::error_code ec;
  auto base = fs::canonical(root, ec);
  if (ec)
    return result;
  auto dir = fs::canonical(directory, ec);
  if (ec)
    return result;
  auto b = base.begin(), d = dir.begin();
  for (; b != base.end(); ++b, ++d)
    if (d == dir.end() || *b != *d)
      return result;
  for (fs::directory_iterator
           it(dir, fs::directory_options::skip_permission_denied, ec),
       end;
       !ec && it != end; it.increment(ec)) {
    std::error_code statusError;
    auto status = it->symlink_status(statusError);
    if (statusError || fs::is_symlink(status))
      continue;
    if (fs::is_directory(status) || fs::is_regular_file(status))
      result.push_back({it->path(), fs::is_directory(status)});
  }
  std::sort(result.begin(), result.end(), [](const auto &a, const auto &b) {
    if (a.directory != b.directory)
      return a.directory > b.directory;
    return a.path.filename() < b.path.filename();
  });
  return result;
}
} // namespace dodev::v2
