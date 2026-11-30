#include "Engine.h"
#include "Catalog.h"
#include <algorithm>
#include <cctype>
#include <fstream>
#include <sqlite3.h>
#include <stdexcept>
namespace intel {
namespace {
bool alpha(unsigned char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}
bool alnum(unsigned char c) { return alpha(c) || (c >= '0' && c <= '9'); }
const std::map<std::string, std::string> &standard() {
  static const std::map<std::string, std::string> data = {
      {"std",
       "vector string string_view map multimap unordered_map "
       "unordered_multimap set multiset unordered_set array deque list "
       "forward_list queue priority_queue stack tuple pair optional variant "
       "any span unique_ptr shared_ptr weak_ptr make_unique make_shared move "
       "forward swap sort stable_sort find find_if count transform copy "
       "accumulate reduce min max clamp begin end size cout cin cerr clog endl "
       "ostream istream ifstream ofstream fstream stringstream mutex "
       "recursive_mutex lock_guard unique_lock scoped_lock thread jthread "
       "atomic condition_variable future promise async chrono filesystem "
       "function bind exception runtime_error logic_error invalid_argument "
       "out_of_range numeric_limits initializer_list allocator regex smatch "
       "regex_search regex_match getline to_string stoi stoll stod visit get "
       "get_if holds_alternative"},
      {"std::filesystem",
       "path exists absolute canonical weakly_canonical current_path "
       "create_directory create_directories remove remove_all rename copy "
       "copy_file directory_iterator recursive_directory_iterator "
       "is_regular_file is_directory file_size last_write_time"},
      {"std::chrono",
       "duration time_point steady_clock system_clock high_resolution_clock "
       "milliseconds seconds minutes hours duration_cast"},
      {"boost::asio", "io_context io_service steady_timer strand post dispatch "
                      "async_read async_write buffer connect async_connect"}};
  return data;
}
std::string lower(std::string s) {
  for (auto &c : s)
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}
std::string u8(const fs::path &p) { return p.u8string(); }
struct DB {
  sqlite3 *db = nullptr;
  explicit DB(const fs::path &p) {
    if (p.empty())
      throw std::runtime_error("Missing database path");
    fs::create_directories(p.parent_path());
    if (sqlite3_open_v2(u8(p).c_str(), &db,
                        SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE,
                        nullptr) != SQLITE_OK) {
      std::string e = db ? sqlite3_errmsg(db) : "SQLite open failed";
      if (db)
        sqlite3_close(db);
      throw std::runtime_error(e);
    }
    sqlite3_busy_timeout(db, 3000);
  }
  ~DB() { sqlite3_close(db); }
  void exec(const char *sql) {
    char *msg = nullptr;
    if (sqlite3_exec(db, sql, nullptr, nullptr, &msg) != SQLITE_OK) {
      std::string e = msg ? msg : sqlite3_errmsg(db);
      sqlite3_free(msg);
      throw std::runtime_error(e);
    }
  }
};
struct Statement {
  DB &d;
  sqlite3_stmt *s = nullptr;
  Statement(DB &db, const char *q) : d(db) {
    if (sqlite3_prepare_v2(d.db, q, -1, &s, nullptr) != SQLITE_OK)
      throw std::runtime_error(sqlite3_errmsg(d.db));
  }
  ~Statement() { sqlite3_finalize(s); }
  void text(int i, const std::string &x) {
    if (sqlite3_bind_text(s, i, x.c_str(), -1, SQLITE_TRANSIENT) != SQLITE_OK)
      throw std::runtime_error("SQLite bind failed");
  }
  void number(int i, sqlite3_int64 x) { sqlite3_bind_int64(s, i, x); }
  bool row() {
    auto r = sqlite3_step(s);
    if (r == SQLITE_ROW)
      return true;
    if (r == SQLITE_DONE)
      return false;
    throw std::runtime_error(sqlite3_errmsg(d.db));
  }
  void run() {
    row();
    reset();
  }
  std::string get(int i) {
    auto p = sqlite3_column_text(s, i);
    return p ? reinterpret_cast<const char *>(p) : "";
  }
  void reset() {
    sqlite3_reset(s);
    sqlite3_clear_bindings(s);
  }
};
void schema(DB &db) {
  db.exec(
      "PRAGMA foreign_keys=ON; CREATE TABLE IF NOT EXISTS files(path TEXT "
      "PRIMARY KEY, language TEXT NOT NULL, stamp TEXT NOT NULL, size INTEGER "
      "NOT NULL, seen INTEGER NOT NULL); CREATE TABLE IF NOT EXISTS terms(path "
      "TEXT REFERENCES files(path) ON DELETE CASCADE, name TEXT NOT NULL, "
      "PRIMARY KEY(path,name)); CREATE TABLE IF NOT EXISTS keywords(language "
      "TEXT NOT NULL,name TEXT NOT NULL,PRIMARY KEY(language,name));");
}
void check(const Cancel &c) {
  if (c && c())
    throw std::runtime_error("Index cancelled");
}
bool skipDir(const fs::path &p) {
  static const std::set<std::string> names = {
      ".git",        ".svn",  ".hg",        ".dodev", "node_modules",
      "build",       "dist",  "target",     ".venv",  "venv",
      "__pycache__", "_deps", "CMakeFiles", ".idea"};
  auto n = u8(p.filename());
  return names.count(n) || n.rfind("build-", 0) == 0;
}
void scan(DB &db, const std::vector<fs::path> &roots, Catalog &out,
          size_t &count, bool &limited, const Cancel &cancel, bool force) {
  db.exec("BEGIN IMMEDIATE");
  try {
    if (force)
      db.exec("DELETE FROM files");
    db.exec("UPDATE files SET seen=0");
    Statement find(db, "SELECT stamp,size FROM files WHERE path=?1"),
        seen(db, "UPDATE files SET seen=1 WHERE path=?1"),
        del(db, "DELETE FROM files WHERE path=?1"),
        add(db, "INSERT INTO files(path,language,stamp,size,seen) "
                "VALUES(?1,?2,?3,?4,1)"),
        term(db, "INSERT OR IGNORE INTO terms(path,name) VALUES(?1,?2)");
    std::set<std::string> visited;
    size_t entries = 0, totalBytes = 0;
    auto file = [&](const fs::path &p) {
      std::error_code ec;
      auto lang = language(p);
      if (lang == "text")
        return;
      auto sz = fs::file_size(p, ec);
      if (ec || sz > 512 * 1024)
        return;
      auto stamp = fs::last_write_time(p, ec);
      if (ec)
        return;
      auto path = u8(fs::absolute(p).lexically_normal());
      if (!visited.insert(path).second)
        return;
      ++count;
      totalBytes += static_cast<size_t>(sz);
      auto st = std::to_string(stamp.time_since_epoch().count());
      find.text(1, path);
      bool unchanged =
          find.row() && find.get(0) == st && find.get(1) == std::to_string(sz);
      find.reset();
      if (unchanged) {
        seen.text(1, path);
        seen.run();
        return;
      }
      std::ifstream in(p, std::ios::binary);
      if (!in)
        return;
      std::string text(static_cast<size_t>(sz), '\0');
      in.read(text.data(), static_cast<std::streamsize>(sz));
      text.resize(static_cast<size_t>(in.gcount()));
      if (text.find('\0') != std::string::npos)
        return;
      del.text(1, path);
      del.run();
      add.text(1, path);
      add.text(2, lang);
      add.text(3, st);
      add.number(4, sz);
      add.run();
      for (auto &w : words(text, 4000)) {
        term.text(1, path);
        term.text(2, w);
        term.run();
      }
    };
    for (auto &root : roots) {
      check(cancel);
      std::error_code ec;
      if (!fs::is_directory(root, ec))
        continue;
      fs::recursive_directory_iterator it(
          root, fs::directory_options::skip_permission_denied, ec),
          end;
      while (it != end) {
        check(cancel);
        if (++entries > 80000 || count >= 4000 ||
            totalBytes >= 64 * 1024 * 1024) {
          limited = true;
          break;
        }
        auto p = it->path();
        std::error_code x;
        if (it->is_symlink(x)) {
          it.disable_recursion_pending();
        } else if (it->is_directory(x)) {
          if (skipDir(p) || it.depth() >= 30)
            it.disable_recursion_pending();
        } else if (it->is_regular_file(x))
          file(p);
        it.increment(ec);
        if (ec) {
          ec.clear();
          if (it == end)
            break;
        }
      }
      if (limited)
        break;
    }
    db.exec("DELETE FROM files WHERE seen=0");
    check(cancel);
    db.exec("COMMIT");
  } catch (...) {
    try {
      db.exec("ROLLBACK");
    } catch (...) {
    }
    throw;
  }
  Statement q(db, "SELECT DISTINCT f.language,t.name FROM terms t JOIN files f "
                  "ON f.path=t.path ORDER BY f.language,t.name LIMIT 100001");
  size_t n = 0;
  while (q.row()) {
    check(cancel);
    if (++n > 100000) {
      limited = true;
      break;
    }
    out[q.get(0)].insert(q.get(1));
  }
}
} // namespace
std::string language(const fs::path &p) {
  auto name = lower(u8(p.filename()));
  if (name == "cmakelists.txt")
    return "cmake";
  if (name == "makefile" || name == "gnumakefile")
    return "make";
  if (p.extension() == ".C")
    return "cpp";
  auto ext = lower(u8(p.extension()));
  if (ext.empty())
    return "text";
  for (auto &l : languages())
    if ((" " + std::string(l.extensions) + " ").find(" " + ext + " ") !=
        std::string::npos)
      return l.id;
  return "text";
}
Words words(const std::string &s, size_t limit) {
  Words out;
  for (size_t i = 0; i < s.size() && out.size() < limit;) {
    if (!alpha(s[i])) {
      ++i;
      continue;
    }
    auto start = i++;
    while (i < s.size() && alnum(s[i]))
      ++i;
    if (i - start >= 2 && i - start <= 128)
      out.insert(s.substr(start, i - start));
  }
  return out;
}
Catalog keywords() {
  Catalog c;
  for (auto &l : languages())
    c[l.id] = words(l.words);
  for (auto &p : standard()) {
    auto w = words(p.second);
    c["cpp"].insert(w.begin(), w.end());
  }
  auto add = [&](const std::string &lang, const std::string &text) {
    auto w = words(text);
    c[lang].insert(w.begin(), w.end());
  };
  add("python", "print len range enumerate zip dict list tuple set str int "
                "float bool open super isinstance sorted map filter sum min "
                "max any all Exception ValueError RuntimeError");
  add("cpp",
      "wxFrame wxPanel wxString wxButton wxApp wxStyledTextCtrl sqlite3_open "
      "sqlite3_close sqlite3_prepare_v2 sqlite3_step sqlite3_finalize");
  add("html", "html head body div span script style link meta title section "
              "article header footer button input form label table tr td img");
  add("css", "color background display flex grid margin padding border width "
             "height position overflow opacity transform transition");
  return c;
}
std::vector<std::string> complete(const Index &idx, const Options &o,
                                  const std::string &lang,
                                  const std::string &prefix,
                                  const std::string &qualifier,
                                  const std::string &document) {
  std::vector<std::string> out;
  Words used;
  auto max = std::min<size_t>(200, o.maximum);
  auto add = [&](const Words &w) {
    for (auto i = w.lower_bound(prefix);
         i != w.end() && i->compare(0, prefix.size(), prefix) == 0 &&
         out.size() < max;
         ++i)
      if ((*i != prefix || prefix.empty()) && used.insert(*i).second)
        out.push_back(*i);
  };
  auto cat = [&](const Catalog &c) {
    auto i = c.find(lang);
    if (i != c.end())
      add(i->second);
  };
  if (!qualifier.empty() && lang == "cpp") {
    auto i = standard().find(qualifier);
    if (i != standard().end() && o.keywords) {
      add(words(i->second));
      return out;
    }
  }
  if (o.keywords)
    cat(idx.keywords);
  if (o.document)
    add(words(document, 6000));
  if (o.workspace)
    cat(idx.workspace);
  if (o.libraries)
    cat(idx.libraries);
  return out;
}
Index build(const fs::path &root, const fs::path &projectDb,
            const fs::path &globalDb, const std::vector<fs::path> &libraries,
            const Cancel &cancel, bool force) {
  Index r;
  r.keywords = keywords();
  check(cancel);
  DB global(globalDb);
  schema(global);
  global.exec("BEGIN IMMEDIATE");
  try {
    global.exec("DELETE FROM keywords");
    Statement s(global, "INSERT INTO keywords VALUES(?1,?2)");
    for (auto &l : r.keywords)
      for (auto &w : l.second) {
        s.text(1, l.first);
        s.text(2, w);
        s.run();
      }
    global.exec("COMMIT");
  } catch (...) {
    global.exec("ROLLBACK");
    throw;
  }
  scan(global, libraries, r.libraries, r.libraryFiles, r.limited, cancel,
       force);
  if (!root.empty()) {
    DB project(projectDb);
    schema(project);
    bool limited = false;
    scan(project, {root}, r.workspace, r.files, limited, cancel, force);
    r.limited = r.limited || limited;
  }
  return r;
}
} // namespace intel
