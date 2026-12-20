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
#include "../src/car_profile_match.h"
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
    // Resolve canonical ID, old root-level IDs, explicitly tagged manual
    // INIs and exact names; reject contradictory IDs and ambiguous names.
    const svr::CarInfo porsche{145, "Porsche 911 GT3 R (992)", "porsche992gt3r"};
    const svr::CarInfo bmw{22, "BMW M4 GT3", "bmwm4gt3"};
    const Candidate p1{selected / "Porsche_911_GT3_R_992.ini", {}, false};
    const Candidate b1{selected / "BMW M4 GT3.INI", {}, false};
    const Candidate p2{selected / "porsche992gt3r.ini", {}, false};
    const Candidate bind{selected / "my custom settings.ini", 145, false};
    const Candidate canonical{carFile(selected,145),145,true};
    const Candidate legacy{selected / "iracing_145.ini",{},false};
    assert(chooseMatch({p1,b1},porsche).file == p1.file);
    assert(chooseMatch({p1,b1},bmw).file == b1.file);
    assert(chooseMatch({p1,p2,b1},porsche).state == MatchState::Ambiguous);
    assert(chooseMatch({p1,p2,bind},porsche).file == bind.file);
    assert(chooseMatch({p1,p2,bind,legacy},porsche).file == legacy.file);
    assert(chooseMatch({canonical,p1,p2,bind,legacy},porsche).file == canonical.file);
    assert(chooseMatch({p1,p2,canonical,b1},bmw).file == b1.file);
    assert(chooseMatch({{selected/"Porsche_911_GT3_R_992.ini",22,false}},porsche).state == MatchState::Missing);
    assert(chooseMatch({{carFile(selected,22),145,true}},porsche).state == MatchState::Missing);
    assert(chooseMatch({{selected/"Porsche.ini",{},false}},porsche).state == MatchState::Missing);
    assert(chooseMatch({{selected/"default.ini",145,false}},porsche).state == MatchState::Missing);
    assert(chooseMatch({{selected/"BMW M4 GT3.ini",{},false}},svr::CarInfo{99,"BMW M4 GT3 EVO","bmwm4gt3evo"}).state == MatchState::Missing);
    assert(chooseMatch({{selected/"Porsche_911_GT3_R_992.ini",-1,false}},porsche).state == MatchState::Missing);

    // Exercise actual selected-folder enumeration, not only candidate ranking.
    auto manualFolder = root / "manual profiles";
    assert(fs::create_directory(manualFolder));
    put(manualFolder / p1.file.filename(), "porsche look");
    put(manualFolder / b1.file.filename(), "bmw look");
    put(manualFolder / "default.ini", "ignore");
    const auto readId = [](const fs::path&) -> std::optional<int> { return {}; };
    bool failed = false;
    assert(resolveProfile(manualFolder,porsche,readId,failed).file.filename() == p1.file.filename() && !failed);
    assert(resolveProfile(manualFolder,bmw,readId,failed).file.filename() == b1.file.filename() && !failed);
    assert(resolveProfile(manualFolder,porsche,readId,failed).file.filename() == p1.file.filename() && !failed);
    put(manualFolder / p2.file.filename(), "also matches");
    assert(resolveProfile(manualFolder,porsche,readId,failed).state == MatchState::Ambiguous && !failed);
    assert(fs::create_directory(carsFolder(manualFolder)));
    put(carFile(manualFolder,145), "canonical look");
    assert(resolveProfile(manualFolder,porsche,readId,failed).file == carFile(manualFolder,145) && !failed);
    assert(resolveProfile(manualFolder,bmw,readId,failed).file.filename() == b1.file.filename() && !failed);
    assert(resolveProfile(root / "not here",porsche,readId,failed).state == MatchState::Missing && failed);
    // A -> B (missing -> retry -> success) -> A. Never repeatedly apply
    // an already loaded profile, and reset on an offline/reconnect cycle.
    AutoSelection state;
    assert(state.shouldAttempt(145,0)); state.attempted(0); state.settle(145);
    assert(!state.shouldAttempt(145,10000));
    assert(state.shouldAttempt(22,10000)); state.attempted(10000);
    assert(!state.shouldAttempt(22,12000));
    assert(state.shouldAttempt(22,15000)); state.attempted(15000); state.settle(22);
    assert(!state.shouldAttempt(22,20000));
    assert(state.shouldAttempt(145,21000)); state.settle(145);
    state.reset(); assert(state.shouldAttempt(145,22000));
    state.settle(145); assert(!state.shouldAttempt(145,30000));
    state.reset(); assert(state.shouldAttempt(145,31000));
    fs::remove_all(root);
    std::cout << "Profile location, copy, matching and automatic-switching tests passed.\n";
}
