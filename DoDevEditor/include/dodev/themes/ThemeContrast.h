#pragma once
#include <algorithm>
#include <cmath>
#include <string_view>
namespace dodev::theme {
struct RGB {
  int r, g, b;
};
inline RGB mix(RGB a, RGB b, double amount) {
  auto c = [&](int x, int y) { return int(std::lround(x + (y - x) * amount)); };
  return {c(a.r, b.r), c(a.g, b.g), c(a.b, b.b)};
}
inline RGB parse(std::string_view s, RGB under) {
  if ((s.size() != 7 && s.size() != 9) || s[0] != '#')
    return under;
  auto hex = [](char c) {
    return c >= '0' && c <= '9'   ? c - '0'
           : c >= 'a' && c <= 'f' ? c - 'a' + 10
           : c >= 'A' && c <= 'F' ? c - 'A' + 10
                                  : -1;
  };
  for (size_t i = 1; i < s.size(); ++i)
    if (hex(s[i]) < 0)
      return under;
  auto v = [&](size_t i) { return hex(s[i]) * 16 + hex(s[i + 1]); };
  return mix(under, {v(1), v(3), v(5)}, s.size() == 9 ? v(7) / 255.0 : 1.0);
}
inline double luminance(RGB c) {
  auto f = [](int x) {
    double v = x / 255.0;
    return v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4);
  };
  return .2126 * f(c.r) + .7152 * f(c.g) + .0722 * f(c.b);
}
inline double contrast(RGB a, RGB b) {
  auto x = luminance(a), y = luminance(b);
  return (std::max(x, y) + .05) / (std::min(x, y) + .05);
}
inline RGB readable(RGB fg, RGB bg, double minimum = 4.5) {
  if (contrast(fg, bg) >= minimum)
    return fg;
  const RGB black{0, 0, 0}, white{255, 255, 255};
  auto target = contrast(black, bg) > contrast(white, bg) ? black : white;
  // Keep the original hue where possible, moving only as far as necessary.
  int lo = 1, hi = 100;
  while (lo < hi) {
    int mid = (lo + hi) / 2;
    if (contrast(mix(fg, target, mid / 100.0), bg) >= minimum)
      hi = mid;
    else
      lo = mid + 1;
  }
  return mix(fg, target, lo / 100.0);
}
} // namespace dodev::theme
