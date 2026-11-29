#pragma once
#include <stdexcept>
#include <string>
#include <vector>
namespace dodev::sdk {
// Length-prefixed UTF-8 fields: safe for tabs, newlines and arbitrary text.
struct TableRow {
  std::string id;
  std::vector<std::string> cells;
  std::string foreground, background;
};
struct TableData {
  std::vector<std::string> columns;
  std::vector<TableRow> rows;
};
inline std::string encodeTable(const TableData &t) {
  std::string out;
  auto put = [&](const std::string &v) {
    out += std::to_string(v.size()) + ":" + v;
  };
  put(std::to_string(t.columns.size()));
  for (auto &c : t.columns)
    put(c);
  put(std::to_string(t.rows.size()));
  for (auto &r : t.rows) {
    if (r.cells.size() != t.columns.size())
      throw std::runtime_error("Invalid table row");
    put(r.id);
    for (auto &c : r.cells)
      put(c);
  }
  bool colors = false;
  for (auto &r : t.rows)
    if (!r.foreground.empty() || !r.background.empty())
      colors = true;
  if (colors) {
    put("colors-v1");
    for (auto &r : t.rows) {
      put(r.foreground);
      put(r.background);
    }
  }
  return out;
}
inline TableData decodeTable(const std::string &data) {
  size_t pos = 0;
  auto get = [&]() {
    auto end = data.find(':', pos);
    if (end == std::string::npos || end - pos > 9 || end == pos)
      throw std::runtime_error("Invalid table field");
    size_t n = 0;
    for (auto i = pos; i < end; ++i) {
      if (data[i] < '0' || data[i] > '9')
        throw std::runtime_error("Invalid table length");
      n = n * 10 + size_t(data[i] - '0');
    }
    pos = end + 1;
    if (n > data.size() - pos)
      throw std::runtime_error("Truncated table field");
    auto v = data.substr(pos, n);
    pos += n;
    return v;
  };
  auto count = [&](size_t max) {
    auto s = get();
    if (s.empty() || s.size() > 8 ||
        s.find_first_not_of("0123456789") != std::string::npos)
      throw std::runtime_error("Invalid table count");
    auto n = std::stoul(s);
    if (n > max)
      throw std::runtime_error("Table limit exceeded");
    return n;
  };
  TableData t;
  auto cols = count(128);
  for (size_t i = 0; i < cols; ++i)
    t.columns.push_back(get());
  auto rows = count(10000);
  for (size_t i = 0; i < rows; ++i) {
    TableRow r;
    r.id = get();
    for (size_t j = 0; j < cols; ++j)
      r.cells.push_back(get());
    t.rows.push_back(std::move(r));
  }
  if (pos != data.size()) {
    if (get() != "colors-v1")
      throw std::runtime_error("Unknown table extension");
    for (auto &r : t.rows) {
      r.foreground = get();
      r.background = get();
      for (auto &c : {r.foreground, r.background})
        if (!c.empty() && (c.size() != 7 || c[0] != '#' ||
                           c.find_first_not_of("0123456789abcdefABCDEF", 1) !=
                               std::string::npos))
          throw std::runtime_error("Invalid row color");
    }
  }
  if (pos != data.size())
    throw std::runtime_error("Trailing table data");
  return t;
}
} // namespace dodev::sdk
