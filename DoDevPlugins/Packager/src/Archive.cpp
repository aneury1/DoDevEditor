#include "Archive.h"
#include <algorithm>
#include <cstdint>
#include <curl/curl.h>
#include <fstream>
#include <memory>
#include <set>
#include <stdexcept>
#include <zlib.h>
namespace packager {
namespace {
constexpr size_t limit = 128u * 1024u * 1024u;
void check(const Cancel &c) {
  if (c && c())
    throw std::runtime_error("Cancelled");
}
void u16(std::string &s, uint16_t n) {
  s += char(n);
  s += char(n >> 8);
}
void u32(std::string &s, uint32_t n) {
  u16(s, uint16_t(n));
  u16(s, uint16_t(n >> 16));
}
bool within(const fs::path &b, const fs::path &p) {
  auto i = b.begin(), j = p.begin();
  for (; i != b.end(); ++i, ++j)
    if (j == p.end() || *i != *j)
      return false;
  return true;
}
std::string read(const fs::path &p, size_t n, const Cancel &cancel) {
  std::ifstream f(p, std::ios::binary);
  if (!f)
    throw std::runtime_error("Cannot read " + p.u8string());
  std::string bytes(n, '\0');
  for (size_t i = 0; i < n;) {
    check(cancel);
    auto len = std::min<size_t>(65536, n - i);
    if (!f.read(&bytes[i], static_cast<std::streamsize>(len)))
      throw std::runtime_error("File changed while reading");
    i += len;
  }
  if (f.peek() != std::char_traits<char>::eof())
    throw std::runtime_error("File changed while reading");
  return bytes;
}
std::string deflateRaw(const std::string &bytes) {
  z_stream z{};
  if (deflateInit2(&z, Z_DEFAULT_COMPRESSION, Z_DEFLATED, -MAX_WBITS, 8,
                   Z_DEFAULT_STRATEGY) != Z_OK)
    throw std::runtime_error("Deflate initialization failed");
  struct End {
    z_stream *z;
    ~End() { deflateEnd(z); }
  } guard{&z};
  std::string out(deflateBound(&z, static_cast<uLong>(bytes.size())), '\0');
  z.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(bytes.data()));
  z.avail_in = static_cast<uInt>(bytes.size());
  z.next_out = reinterpret_cast<Bytef *>(&out[0]);
  z.avail_out = static_cast<uInt>(out.size());
  if (deflate(&z, Z_FINISH) != Z_STREAM_END)
    throw std::runtime_error("Deflate failed");
  out.resize(z.total_out);
  return out;
}
} // namespace
std::vector<fs::path> decodeSelection(const std::string &s) {
  std::vector<fs::path> r;
  size_t p = 0;
  while (p < s.size()) {
    auto sep = s.find(':', p);
    if (sep == std::string::npos || sep == p || sep - p > 9 ||
        s.find_first_not_of("0123456789", p) < sep)
      throw std::runtime_error("Invalid selection");
    auto len = std::stoul(s.substr(p, sep - p));
    p = sep + 1;
    if (!len || len > s.size() - p)
      throw std::runtime_error("Invalid selection length");
    r.push_back(fs::u8path(s.substr(p, len)));
    p += len;
  }
  return r;
}
std::string archive(const fs::path &root, const std::vector<fs::path> &selected,
                    bool whole, const Cancel &cancel) {
  if (root.empty())
    throw std::runtime_error("Open a workspace folder first");
  auto base = fs::canonical(root);
  if (base == base.root_path())
    throw std::runtime_error("Filesystem root is not supported");
  auto items = whole ? std::vector<fs::path>{base} : selected;
  if (items.empty())
    throw std::runtime_error("Select files or folders first");
  std::set<fs::path> paths;
  auto add = [&](const fs::path &p) {
    check(cancel);
    if (paths.size() >= 20000)
      throw std::runtime_error("Package exceeds 20,000 entries");
    auto st = fs::symlink_status(p);
    if (!fs::is_regular_file(st) && !fs::is_directory(st))
      throw std::runtime_error("Symlink or special file: " + p.u8string());
    paths.insert(p);
  };
  for (auto p : items) {
    p = fs::absolute(p).lexically_normal();
    if (!within(base, p))
      throw std::runtime_error("Selection is outside workspace");
    auto cur = base;
    for (auto &part : p.lexically_relative(base)) {
      if (part == ".")
        continue;
      cur /= part;
      if (fs::is_symlink(fs::symlink_status(cur)))
        throw std::runtime_error("Symlink not supported");
    }
    add(p);
    if (fs::is_directory(p))
      for (auto &e : fs::recursive_directory_iterator(p))
        add(e.path());
  }
  std::string out, central;
  size_t total = 0;
  auto relativeBase = whole || paths.count(base) ? base.parent_path() : base;
  for (auto &p : paths) {
    check(cancel);
    bool dir = fs::is_directory(p);
    auto name = p.lexically_relative(relativeBase).generic_u8string();
    if (dir)
      name += '/';
    if (name.empty() || name.size() > 65535 ||
        name.find('\\') != std::string::npos)
      throw std::runtime_error("Unsupported ZIP entry name");
    auto n = dir ? 0 : fs::file_size(p);
    if (n > limit || total + n > limit)
      throw std::runtime_error("Package exceeds 128 MiB input limit");
    total += static_cast<size_t>(n);
    auto raw = dir ? std::string{} : read(p, static_cast<size_t>(n), cancel);
    auto crc = static_cast<uint32_t>(
        crc32(0, reinterpret_cast<const Bytef *>(raw.data()),
              static_cast<uInt>(raw.size())));
    auto compressed = raw.empty() ? std::string{} : deflateRaw(raw);
    bool use = compressed.size() < raw.size();
    auto &data = use ? compressed : raw;
    uint32_t offset = static_cast<uint32_t>(out.size());
    auto common = [&](std::string &s) {
      u16(s, 20);
      u16(s, 0x800);
      u16(s, use ? 8 : 0);
      u16(s, 0);
      u16(s, 33);
      u32(s, crc);
      u32(s, static_cast<uint32_t>(data.size()));
      u32(s, static_cast<uint32_t>(raw.size()));
      u16(s, static_cast<uint16_t>(name.size()));
      u16(s, 0);
    };
    u32(out, 0x04034b50);
    common(out);
    out += name;
    out += data;
    u32(central, 0x02014b50);
    u16(central, 20);
    common(central);
    u16(central, 0);
    u16(central, 0);
    u16(central, 0);
    u32(central, dir ? 16 : 0);
    u32(central, offset);
    central += name;
    if (out.size() + central.size() > limit + 8 * 1024 * 1024)
      throw std::runtime_error("ZIP metadata limit exceeded");
  }
  auto offset = out.size();
  out += central;
  u32(out, 0x06054b50);
  u16(out, 0);
  u16(out, 0);
  u16(out, static_cast<uint16_t>(paths.size()));
  u16(out, static_cast<uint16_t>(paths.size()));
  u32(out, static_cast<uint32_t>(central.size()));
  u32(out, static_cast<uint32_t>(offset));
  u16(out, 0);
  return out;
}
void save(const fs::path &p, const std::string &bytes) {
  if (p.empty() || fs::exists(fs::symlink_status(p)))
    throw std::runtime_error(
        "Choose a new ZIP filename; existing files are not overwritten");
  auto parent = fs::canonical(p.parent_path().empty() ? fs::current_path()
                                                      : p.parent_path());
  auto target = parent / p.filename();
  std::ofstream f(target, std::ios::binary | std::ios::out);
  if (!f)
    throw std::runtime_error("Cannot open destination");
  f.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
  f.close();
  if (!f) {
    std::error_code ec;
    fs::remove(target, ec);
    throw std::runtime_error("Cannot save complete ZIP");
  }
}
std::string qrText(const std::string &bytes) {
  if (bytes.size() > 1700)
    throw std::runtime_error("Single QR supports up to 1700 ZIP bytes; use "
                             "HTTP upload or save to disk for larger archives");
  const char *alphabet =
      "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  std::string out = "DODEVZIP1:";
  unsigned v = 0;
  int bits = 0;
  for (unsigned char c : bytes) {
    v = (v << 8) | c;
    bits += 8;
    while (bits >= 6) {
      bits -= 6;
      out += alphabet[(v >> bits) & 63];
    }
  }
  if (bits)
    out += alphabet[(v << (6 - bits)) & 63];
  while ((out.size() - 10) % 4)
    out += '=';
  return out;
}
std::string upload(const std::string &url, const std::string &bytes,
                   const std::string &token, bool multipart,
                   const Cancel &cancel) {
  if (url.rfind("http://", 0) != 0 && url.rfind("https://", 0) != 0)
    throw std::runtime_error("Use an HTTP or HTTPS URL");
  if (token.find_first_of("\r\n") != std::string::npos)
    throw std::runtime_error("Invalid authorization token");
  if (!token.empty() && url.rfind("https://", 0) != 0)
    throw std::runtime_error("Bearer token requires HTTPS");
  static const auto init = curl_global_init(CURL_GLOBAL_DEFAULT);
  if (init != CURLE_OK)
    throw std::runtime_error("curl initialization failed");
  std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> c(curl_easy_init(),
                                                        curl_easy_cleanup);
  if (!c)
    throw std::runtime_error("Cannot create HTTP connection");
  auto *h = c.get();
  curl_easy_setopt(h, CURLOPT_URL, url.c_str());
  curl_easy_setopt(h, CURLOPT_NOSIGNAL, 1L);
  curl_easy_setopt(h, CURLOPT_CONNECTTIMEOUT, 15L);
  curl_easy_setopt(h, CURLOPT_TIMEOUT, 180L);
  curl_easy_setopt(h, CURLOPT_FOLLOWLOCATION, 0L);
  curl_easy_setopt(h, CURLOPT_SSL_VERIFYPEER, 1L);
  curl_easy_setopt(h, CURLOPT_SSL_VERIFYHOST, 2L);
  curl_easy_setopt(h, CURLOPT_NOPROGRESS, 0L);
  curl_easy_setopt(
      h, CURLOPT_XFERINFOFUNCTION,
      +[](void *p, curl_off_t, curl_off_t, curl_off_t, curl_off_t) -> int {
        auto &f = *static_cast<const Cancel *>(p);
        return f && f() ? 1 : 0;
      });
  curl_easy_setopt(h, CURLOPT_XFERINFODATA, &cancel);
  std::string response;
  curl_easy_setopt(
      h, CURLOPT_WRITEFUNCTION,
      +[](char *p, size_t s, size_t n, void *d) -> size_t {
        auto &r = *static_cast<std::string *>(d);
        auto len = s * n;
        if (r.size() + len > 65536)
          return 0;
        r.append(p, len);
        return len;
      });
  curl_easy_setopt(h, CURLOPT_WRITEDATA, &response);
  curl_slist *headers = nullptr;
  if (!multipart)
    headers = curl_slist_append(headers, "Content-Type: application/zip");
  if (!token.empty())
    headers =
        curl_slist_append(headers, ("Authorization: Bearer " + token).c_str());
  std::unique_ptr<curl_slist, decltype(&curl_slist_free_all)> hdr(
      headers, curl_slist_free_all);
  curl_easy_setopt(h, CURLOPT_HTTPHEADER, headers);
  std::unique_ptr<curl_mime, decltype(&curl_mime_free)> mime(nullptr,
                                                             curl_mime_free);
  if (multipart) {
    mime.reset(curl_mime_init(h));
    if (!mime)
      throw std::runtime_error("Cannot create multipart body");
    auto *part = curl_mime_addpart(mime.get());
    if (!part || curl_mime_name(part, "file") ||
        curl_mime_filename(part, "package.zip") ||
        curl_mime_type(part, "application/zip") ||
        curl_mime_data(part, bytes.data(), bytes.size()))
      throw std::runtime_error("Cannot create multipart upload");
    curl_easy_setopt(h, CURLOPT_MIMEPOST, mime.get());
  } else {
    curl_easy_setopt(h, CURLOPT_POST, 1L);
    curl_easy_setopt(h, CURLOPT_POSTFIELDSIZE_LARGE,
                     static_cast<curl_off_t>(bytes.size()));
    curl_easy_setopt(h, CURLOPT_POSTFIELDS, bytes.data());
  }
  check(cancel);
  auto result = curl_easy_perform(h);
  if (result != CURLE_OK)
    throw std::runtime_error(std::string("Upload failed: ") +
                             curl_easy_strerror(result));
  long status = 0;
  curl_easy_getinfo(h, CURLINFO_RESPONSE_CODE, &status);
  if (status < 200 || status >= 300)
    throw std::runtime_error("HTTP " + std::to_string(status));
  return "HTTP " + std::to_string(status) + "\n" + response;
}
} // namespace packager
