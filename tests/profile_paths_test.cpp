// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Samviljan
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <chrono>
#include <fstream>
#include <iostream>
#include <iterator>
#include "../src/profile_paths.h"
using namespace svr::profiles;
static void put(const fs::path& file, const char* text) {
    std::ofstream out(file, std::ios::binary);
    out << text;
    assert(out.good());
}
static std::string get(const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}
int main() {
    auto root = fs::temp_directory_path() / ("svr-profile-test-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    auto old = root / "old profiles";
    auto selected = root / "selected profiles";
    assert(fs::create_directories(old / "cars"));
    assert(fs::create_directories(selected / "cars"));
    assert(defaultFile(old) == old / "default.ini");
    assert(carFile(selected, 145) == selected / "cars" / "iracing_145.ini");
    assert(carFile(selected, -1).empty());
    assert(carFile({}, 145).empty());
    assert(defaultFile({}).empty());
    put(defaultFile(old), "old default");
    put(old / "Manual.INI", "manual");
    put(old / "ignore.txt", "not a profile");
    put(carFile(old, 145), "old porsche");
    put(carFile(old, 22), "old bmw");
    put(defaultFile(selected), "existing default");
    put(carFile(selected, 145), "existing porsche");
    auto r = copyProfiles(old, selected);
    assert(r.failed == 0 && r.copied == 2 && r.skipped == 2);
    assert(get(defaultFile(selected)) == "existing default");
    assert(get(carFile(selected, 145)) == "existing porsche");
    assert(get(carFile(selected, 22)) == "old bmw");
    assert(get(selected / "Manual.INI") == "manual");
    assert(!fs::exists(selected / "ignore.txt"));
    assert(get(carFile(old, 145)) == "old porsche");
    r = copyProfiles(old, selected);
    assert(r.failed == 0 && r.copied == 0 && r.skipped == 4);
    r = copyProfiles(selected, selected);
    assert(r.failed == 0 && r.copied == 0);
    auto empty = root / "empty";
    assert(fs::create_directory(empty));
    r = copyProfiles(empty, selected);
    assert(r.failed == 0 && r.copied == 0);
    r = copyProfiles(root / "missing", selected);
    assert(r.failed != 0);
    auto newFolder = root / fs::u8path(u8"new folder – asetukset ä");
    assert(fs::create_directory(newFolder));
    r = copyProfiles(old, newFolder);
    assert(r.failed == 0 && r.copied == 4 && r.skipped == 0);
    assert(get(defaultFile(newFolder)) == "old default");
    assert(get(carFile(newFolder, 22)) == "old bmw");
    fs::remove_all(root);
    std::cout << "Profile location and non-destructive copy tests passed.\n";
}
