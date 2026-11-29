#include <algorithm>
#include <cctype>
#include <dodev/v2/Utf8Path.h>
#include <dodev/v2/WorkspaceFiles.h>
#include <dodev/v2/WorkspaceSearch.h>
#include <fstream>
#include <regex>
#include <sstream>
namespace dodev::v2 {
namespace fs = std::filesystem;
// The same root-isolated enumeration as the explorer; do not follow links.
FileIndex indexWorkspace(const fs::path &root, size_t limit,
                         const std::atomic<bool> *cancelled) {
  FileIndex out;
  if (root.empty())
    return out;
  std::vector<fs::path> pending{root};
  size_t visited = 0;
  while (!pending.empty()) {
    if (cancelled && *cancelled)
      return out;
    auto dir = pending.back();
    pending.pop_back();
    if (++visited > 20000) {
      out.limited = true;
      break;
    }
    for (const auto &e : workspaceEntries(root, dir)) {
      if (e.directory) {
        auto n = e.path.filename();
        if (n != ".git" && n != ".dodev" && n != "node_modules" &&
            n != ".cache")
          pending.push_back(e.path);
      } else {
        if (out.files.size() >= limit) {
          out.limited = true;
          return out;
        }
        out.files.push_back(e.path);
      }
    }
  }
  return out;
}
static bool glob(const std::string &p, const std::string &s) {
  size_t i = 0, j = 0, star = std::string::npos, back = 0;
  while (j < s.size()) {
    if (i < p.size() && (p[i] == '?' || p[i] == s[j])) {
      ++i;
      ++j;
    } else if (i < p.size() && p[i] == '*') {
      star = i++;
      back = j;
    } else if (star != std::string::npos) {
      i = star + 1;
      j = ++back;
    } else
      return false;
  }
  while (i < p.size() && p[i] == '*')
    ++i;
  return i == p.size();
}
static bool patterns(const std::string &list, const std::string &path,
                     const std::string &name) {
  std::istringstream in(list);
  std::string p;
  while (std::getline(in, p, ',')) {
    auto a = p.find_first_not_of(" \t"), b = p.find_last_not_of(" \t");
    if (a != std::string::npos) {
      p = p.substr(a, b - a + 1);
      if (glob(p, path) || glob(p, name))
        return true;
    }
  }
  return false;
}
static std::string lower(std::string s) {
  for (auto &c : s)
    c = char(std::tolower(static_cast<unsigned char>(c)));
  return s;
}
static bool word(char c) {
  return std::isalnum(static_cast<unsigned char>(c)) || c == '_';
}
SearchResult searchWorkspace(const fs::path &root, const SearchOptions &opt,
                             size_t maxHits,
                             const std::atomic<bool> *cancelled) {
  SearchResult out;
  if (opt.text.empty() || root.empty() || !maxHits)
    return out;
  if (opt.text.size() > 1024)
    throw std::runtime_error("Search pattern exceeds 1024 bytes");
  std::regex re;
  if (opt.regex)
    re = std::regex(opt.text, opt.matchCase
                                  ? std::regex::ECMAScript
                                  : std::regex::ECMAScript | std::regex::icase);
  auto needle = opt.matchCase ? opt.text : lower(opt.text);
  auto index = indexWorkspace(root, 20000, cancelled);
  out.limited = index.limited;
  size_t totalBytes = 0;
  for (auto &p : index.files) {
    if (cancelled && *cancelled)
      return out;
    std::error_code ec;
    auto rel = pathToUtf8(p.lexically_relative(root));
    auto name = pathToUtf8(p.filename());
    if ((!opt.include.empty() && !patterns(opt.include, rel, name)) ||
        patterns(opt.exclude, rel, name))
      continue;
    auto size = fs::file_size(p, ec);
    if (ec || size > 2 * 1024 * 1024) {
      ++out.skipped;
      continue;
    }
    if (totalBytes + size > 64 * 1024 * 1024) {
      out.limited = true;
      break;
    }
    totalBytes += size;
    std::ifstream f(p, std::ios::binary);
    if (!f) {
      ++out.skipped;
      continue;
    }
    std::string text(static_cast<size_t>(size), '\0');
    f.read(text.data(), static_cast<std::streamsize>(text.size()));
    text.resize(static_cast<size_t>(f.gcount()));
    if (text.find('\0') != std::string::npos) {
      ++out.skipped;
      continue;
    }
    ++out.scanned;
    std::istringstream lines(text);
    std::string line;
    size_t n = 0;
    while (std::getline(lines, line)) {
      if (cancelled && *cancelled)
        return out;
      ++n;
      if (!line.empty() && line.back() == '\r')
        line.pop_back();
      if (line.size() > 16384) {
        ++out.skipped;
        continue;
      }
      auto add = [&](size_t pos, size_t len) {
        if (opt.wholeWord &&
            ((pos && word(line[pos - 1])) ||
             (pos + len < line.size() && word(line[pos + len]))))
          return false;
        out.hits.push_back(
            {p, n, pos + 1, line.substr(pos > 120 ? pos - 120 : 0, 300)});
        return out.hits.size() >= maxHits;
      };
      if (opt.regex) {
        for (std::sregex_iterator it(line.begin(), line.end(), re), end;
             it != end; ++it)
          if (add(it->position(), it->length())) {
            out.limited = true;
            return out;
          }
      } else {
        auto hay = opt.matchCase ? line : lower(line);
        size_t pos = 0;
        while ((pos = hay.find(needle, pos)) != std::string::npos) {
          if (add(pos, needle.size())) {
            out.limited = true;
            return out;
          }
          pos += needle.size();
        }
      }
    }
  }
  return out;
}
} // namespace dodev::v2
