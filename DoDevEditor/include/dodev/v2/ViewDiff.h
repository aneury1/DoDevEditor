#pragma once
#include <dodev/v2/Host.h>
namespace dodev::v2 {
inline bool sameView(const View &a, const View &b,
                     bool ignoreReadOnlyText = false) {
  if (a.id != b.id || a.owner != b.owner || a.factory != b.factory ||
      a.title != b.title || a.location != b.location ||
      a.controls.size() != b.controls.size())
    return false;
  for (size_t i = 0; i < a.controls.size(); ++i) {
    auto &x = a.controls[i];
    auto &y = b.controls[i];
    if (x.type != y.type || x.id != y.id || x.label != y.label ||
        (x.value != y.value &&
         !(ignoreReadOnlyText &&
           (x.type == DODEV2_TEXT_VIEWER || x.type == DODEV2_STATUS_FIELD))) ||
        x.command != y.command || x.selection != y.selection)
      return false;
  }
  return true;
}
} // namespace dodev::v2
