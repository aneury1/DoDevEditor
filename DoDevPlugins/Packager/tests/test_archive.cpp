#include "Archive.h"
#include "QRMatrix.h"
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace packager;
void require(bool v) {
  if (!v)
    throw std::runtime_error("assertion failed");
}
template <class F> void rejects(F f) {
  bool failed = false;
  try {
    f();
  } catch (...) {
    failed = true;
  }
  require(failed);
}
int main(int argc, char **argv) {
  if (argc < 2)
    return 2;
  auto base = fs::absolute(fs::u8path(argv[1]));
  fs::remove_all(base);
  auto root = base / "project";
  fs::create_directories(root / "empty");
  fs::create_directories(root / "sub");
  std::ofstream(root / "a.txt") << "hello";
  std::ofstream(root / "sub" / "b.txt") << std::string(500, 'b');
  auto a = archive(root, {}, true);
  require(a.substr(0, 4) == "PK\x03\x04");
  save(base / "whole.zip", a);
  auto b = archive(root, {root / "sub", root / "sub" / "b.txt"}, false);
  save(base / "selected.zip", b);
  require(b.find("a.txt") == std::string::npos);
  auto qr = qrText(a);
  require(qr.rfind("DODEVZIP1:", 0) == 0);
  require(!dodevqr::toPng(dodevqr::encode(qr)).empty());
  std::ofstream(base / "encoded.txt") << qr;
  rejects([&] { save(base / "whole.zip", a); });
  rejects([&] { archive(root, {base}, false); });
  rejects([&] { archive(root, {}, false); });
  rejects([&] { qrText(std::string(1701, 'a')); });
  rejects([&] { archive(root, {}, true, [] { return true; }); });
  auto path = (root / "a.txt").u8string();
  require(decodeSelection(std::to_string(path.size()) + ":" + path).at(0) ==
          root / "a.txt");
  if (argc > 2)
    std::cout << upload(argv[2], a, "", argc > 3) << '\n';
}
