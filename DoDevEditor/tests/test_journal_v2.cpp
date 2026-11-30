#include <chrono>
#include <cstdlib>
#include <dodev/sdk/TableData.h>
#include <dodev/settings/Json.h>
#include <dodev/v2/Host.h>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <thread>
using namespace dodev::v2;
using namespace dodev::sdk;
#define CHECK(x)                                                               \
  do {                                                                         \
    if (!(x))                                                                  \
      throw std::runtime_error(#x);                                            \
  } while (0)
int main(int argc, char **argv) {
  try {
    CHECK(argc == 4);
    fs::path base = argv[2];
    fs::remove_all(base);
    fs::create_directories(base / "project");
    fs::create_directories(base / "other");
#ifndef _WIN32
    auto path = std::string(argv[3]) + ":" +
                (std::getenv("PATH") ? std::getenv("PATH") : "");
    setenv("PATH", path.c_str(), 1);
#endif
    Host host(base / "home");
    host.workspace(base / "project", true);
    std::string error;
    CHECK(host.load(argv[1], error));
    auto view = [&](const std::string &f) {
      Dodev2View id = 0;
      for (auto &x : host.views())
        if (x.second.factory == f)
          id = x.first;
      if (!id)
        throw std::runtime_error("Missing " + f);
      return id;
    };
    auto value = [&](Dodev2View v, const std::string &k) {
      for (auto &c : host.views().at(v).controls)
        if (c.id == k)
          return c.value;
      throw std::runtime_error("Missing " + k);
    };
    auto set = [&](Dodev2View v, const std::string &k, const std::string &s) {
      CHECK(host.setValue(v, k, s));
    };
    auto f = view("journal.workspace");
    auto w = f;
    CHECK(host.workspaceFactories().size() == 1);
    CHECK(!host.setValue(w, "auth", "Invalid"));
    CHECK(decodeTable(value(f, "rules")).rows.empty());
    CHECK(host.execute("journal.rule.add", f));
    auto e = view("journal.rule");
    set(e, "name", "Errors");
    set(e, "type", "marker");
    set(e, "payload", "failure");
    set(e, "regex", "true");
    set(e, "foreground", "#FFFFFF");
    set(e, "background", "#804000");
    set(e, "application", "APP1");
    set(e, "minPriority", "0");
    set(e, "maxPriority", "3");
    CHECK(host.execute("journal.rule.save", e));
    auto t = decodeTable(value(f, "rules"));
    CHECK(t.rows.size() == 1 && t.rows[0].foreground == "#FFFFFF" &&
          t.rows[0].background == "#804000");
    set(e, "payload", "[");
    CHECK(host.execute("journal.rule.save", e));
    CHECK(value(e, "status").find("regular expression") != std::string::npos);
    CHECK(decodeTable(value(f, "rules")).rows.size() == 1);
    CHECK(host.selectRow(f, "rules", "0"));
    CHECK(host.execute("journal.rule.duplicate", f));
    CHECK(decodeTable(value(f, "rules")).rows.size() == 2);
    CHECK(host.selectRow(f, "rules", "1"));
    CHECK(host.execute("journal.rule.up", f));
    CHECK(decodeTable(value(f, "rules")).rows[0].cells[1] == "Errors copy");
    CHECK(host.selectRow(f, "rules", "0"));
    CHECK(host.execute("journal.rule.toggle", f));
    CHECK(decodeTable(value(f, "rules")).rows[0].cells[0] == "No");
    CHECK(host.selectRow(f, "rules", "0"));
    CHECK(host.execute("journal.rule.delete", f));
    CHECK(decodeTable(value(f, "rules")).rows.size() == 1);
    set(f, "enabled", "false");
    CHECK(host.execute("journal.apply", f));
    CHECK(value(f, "enabled") == "false");
    auto storage =
        base / "project" / ".dodev" / "plugins" / "com.dodev.remotejournal";
    auto read = [](const fs::path &p) {
      std::ifstream in(p);
      std::ostringstream s;
      s << in.rdbuf();
      return s.str();
    };
    dodev::Json j;
    CHECK(dodev::Json::parse(read(storage / "filters.json"), j));
    CHECK(j["rules"].asArray().size() == 1 && !j["enabled"].boolean(true));
    CHECK(j["rules"].asArray()[0]["application"].string() == "APP1");
    auto savedFilters = read(storage / "filters.json");
    {
      std::ofstream out(storage / "filters.json");
      out << "{malformed";
    }
    CHECK(host.execute("journal.filters.reload", f));
    CHECK(host.execute("journal.apply", f));
    CHECK(read(storage / "filters.json") == "{malformed");
    {
      std::ofstream out(storage / "filters.json");
      out << savedFilters;
    }
    CHECK(host.execute("journal.filters.reload", f));
    CHECK(decodeTable(value(f, "rules")).rows.size() == 1);
    set(w, "host", "localhost");
    set(w, "user", "test");
    set(w, "auth", "Password");
    set(w, "password", "fixture-password-78");
    CHECK(host.execute("journal.profile.save", w));
    auto profile = read(storage / "profile.json");
    CHECK(profile.find("fixture-password-78") == std::string::npos &&
          profile.find("Password") != std::string::npos);
    CHECK(host.execute("journal.start", w));
    CHECK(value(w, "password").empty());
#ifndef _WIN32
    auto capture = view("journal.capture");
    for (int i = 0; i < 100; ++i) {
      std::this_thread::sleep_for(std::chrono::milliseconds(20));
      host.pollViews();
      if (value(capture, "logs").find("fixture success") != std::string::npos)
        break;
    }
    CHECK(value(capture, "logs").find("fixture failure") != std::string::npos);
    set(f, "enabled", "true");
    CHECK(host.execute("journal.apply", f));
    auto rows = decodeTable(value(capture, "logs")).rows;
    CHECK(!rows.empty() && rows[0].foreground == "#FFFFFF" &&
          rows[0].background == "#804000");
    CHECK(rows.size() == 2);
    CHECK(host.selectRow(capture, "logs", rows[0].id));
    auto output = host.takeOutputOpenRequest();
    CHECK(output && value(output, "payload") == "fixture failure");
    CHECK(host.selectRow(capture, "logs", rows[1].id));
    CHECK(host.takeOutputOpenRequest() == output &&
          value(output, "payload") == "fixture success");
    set(capture, "quickPayload", "FAIL");
    CHECK(host.pollViews());
    CHECK(decodeTable(value(capture, "logs")).rows.size() == 1);
    set(capture, "quickMode", "Regex");
    set(capture, "quickPayload", "[");
    CHECK(host.execute("journal.quick.apply", capture));
    CHECK(value(capture, "status").find("regular expression") !=
          std::string::npos);
    CHECK(decodeTable(value(capture, "logs")).rows.size() == 1);
    set(capture, "quickPayload", "success$");
    set(capture, "quickApp", "app2");
    CHECK(host.execute("journal.quick.apply", capture));
    CHECK(decodeTable(value(capture, "logs")).rows[0].id == rows[1].id);
    set(capture, "quickFrom", "2030-01-01");
    CHECK(host.execute("journal.quick.apply", capture));
    CHECK(decodeTable(value(capture, "logs")).rows.empty());
    CHECK(host.execute("journal.quick.clear", capture));
    CHECK(decodeTable(value(capture, "logs")).rows.size() == 2);
    set(w, "password", "fixture-password-78");
    CHECK(host.execute("journal.start", w));
    auto second = view("journal.capture");
    CHECK(second != capture);
    for (int i = 0; i < 100; ++i) {
      std::this_thread::sleep_for(std::chrono::milliseconds(20));
      host.pollViews();
      if (value(second, "logs").find("fixture success") != std::string::npos)
        break;
    }
    CHECK(host.selectRow(second, "logs", rows[0].id));
    auto secondOutput = host.takeOutputOpenRequest();
    CHECK(secondOutput != output &&
          value(secondOutput, "payload") == "fixture failure");
    CHECK(host.views().at(secondOutput).title ==
          "Journal Payload #" + std::to_string(second));
    CHECK(value(output, "payload") == "fixture success");
    CHECK(host.close(second));
    CHECK(!host.views().count(secondOutput) && host.views().count(output));
    CHECK(host.close(output));
    CHECK(host.selectRow(capture, "logs", rows[0].id));
    auto reopened = host.takeOutputOpenRequest();
    CHECK(reopened != output &&
          value(reopened, "payload") == "fixture failure");
    CHECK(host.execute("journal.stop", capture));
    CHECK(host.close(capture));
    CHECK(!host.views().count(reopened));
#else
    CHECK(value(w, "status").find("POSIX") != std::string::npos);
#endif
    host.workspace(base / "other", true);
    CHECK(decodeTable(value(view("journal.workspace"), "rules")).rows.empty());
    host.workspace(base / "project", true);
    CHECK(decodeTable(value(view("journal.workspace"), "rules")).rows.size() ==
          1);
    CHECK(host.unload("com.dodev.remotejournal"));
    CHECK(host.load(argv[1], error));
    CHECK(decodeTable(value(view("journal.workspace"), "rules")).rows.size() ==
          1);
    std::cout << "Journal graphical CRUD, JSON scope, password "
                 "clearing/profile, marker colors and lifecycle passed\n";
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
