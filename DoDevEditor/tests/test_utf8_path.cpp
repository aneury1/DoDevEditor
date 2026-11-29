#include <dodev/v2/Utf8Path.h>
#include <iostream>
int main() {
  using namespace dodev::v2;
  const std::string utf8 =
      "project with spaces/\xc3\xb1-\xe6\x96\x87\xe4\xbb\xb6.cpp";
  auto path = pathFromUtf8(utf8);
  // Native separators may differ, but each component must round trip unchanged.
  if (pathToUtf8(path.filename()) != utf8.substr(utf8.find('/') + 1))
    return 1;
  if (pathFromUtf8(pathToUtf8(path)) != path)
    return 2;
  if (!pathToUtf8({}).empty())
    return 3;
  std::cout << "UTF-8 path round trip passed\n";
}
