#pragma once
#include <algorithm>
#include <filesystem>
#include <stdexcept>
#include <vector>
namespace dodev::v2::fileops {
namespace fs = std::filesystem;
inline bool within(const fs::path &base, const fs::path &p) {
  auto i = base.begin(), j = p.begin();
  for (; i != base.end(); ++i, ++j)
    if (j == p.end() || *i != *j)
      return false;
  return true;
}
inline fs::path checked(const fs::path &root, const fs::path &p) {
  if (root.empty())
    throw std::runtime_error("Open a workspace first");
  auto b = fs::canonical(root), a = fs::absolute(p).lexically_normal();
  auto r = fs::absolute(root).lexically_normal();
  if (!within(r, a))
    throw std::runtime_error("Path outside workspace");
  auto current = r;
  for (auto &part : a.lexically_relative(r)) {
    if (part == ".")
      continue;
    current /= part;
    if (fs::is_symlink(fs::symlink_status(current)))
      throw std::runtime_error("Symbolic links are not supported");
  }
  auto c = fs::canonical(a);
  if (!within(b, c))
    throw std::runtime_error("Path outside workspace");
  return c;
}
inline std::vector<fs::path> selected(const fs::path &root,
                                      const std::vector<fs::path> &paths,
                                      bool allowRoot = false) {
  std::vector<fs::path> out;
  for (auto &p : paths) {
    auto c = checked(root, p);
    if (!allowRoot && c == fs::canonical(root))
      throw std::runtime_error("Cannot modify the workspace root");
    out.push_back(c);
  }
  std::sort(out.begin(), out.end());
  std::vector<fs::path> clean;
  for (auto &p : out)
    if (std::none_of(clean.begin(), clean.end(),
                     [&](auto &q) { return within(q, p); }))
      clean.push_back(p);
  return clean;
}
inline void validateTree(const fs::path &p) {
  auto check = [](const fs::path &x) {
    auto s = fs::symlink_status(x);
    if (!fs::is_regular_file(s) && !fs::is_directory(s))
      throw std::runtime_error("Selection contains a symlink or special file");
  };
  check(p);
  if (fs::is_directory(p))
    for (auto &e : fs::recursive_directory_iterator(p))
      check(e.path());
}
inline void transfer(const fs::path &root, const std::vector<fs::path> &paths,
                     const fs::path &dest, bool cut) {
  auto src = selected(root, paths);
  auto target = checked(root, dest);
  if (!fs::is_directory(target))
    throw std::runtime_error("Paste destination is not a directory");
  std::vector<fs::path> targets;
  for (auto &p : src) {
    validateTree(p);
    auto to = target / p.filename();
    if (within(p, to) || fs::exists(fs::symlink_status(to)) ||
        std::find(targets.begin(), targets.end(), to) != targets.end())
      throw std::runtime_error(
          "Destination already exists or is inside source");
    targets.push_back(to);
  }
  for (size_t i = 0; i < src.size(); ++i) {
    if (cut)
      fs::rename(src[i], targets[i]);
    else
      fs::copy(src[i], targets[i],
               fs::copy_options::recursive | fs::copy_options::copy_symlinks);
  }
}
} // namespace dodev::v2::fileops
