// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Samviljan
#pragma once
#include <filesystem>
#include <string>
#include <cctype>
#include <system_error>

namespace svr::profiles {
namespace fs = std::filesystem;
inline fs::path defaultFile(const fs::path& root) {
    return root.empty() ? fs::path{} : root / L"default.ini";
}
inline fs::path carsFolder(const fs::path& root) {
    return root.empty() ? fs::path{} : root / L"cars";
}
inline fs::path carFile(const fs::path& root, int id) {
    return root.empty() || id < 0 ? fs::path{} : carsFolder(root) / (L"iracing_" + std::to_wstring(id) + L".ini");
}
inline bool isDirectory(const fs::path& path) {
    std::error_code ec;
    return !path.empty() && fs::is_directory(path, ec) && !ec;
}
inline bool sameDirectory(const fs::path& a, const fs::path& b) {
    std::error_code ec;
    return !a.empty() && !b.empty() && fs::equivalent(a, b, ec) && !ec;
}
inline bool isIni(const fs::path& p) {
    auto ext = p.extension().u8string();
    for (auto& ch : ext) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return ext == ".ini";
}
struct CopyResult {
    unsigned copied = 0, skipped = 0, failed = 0;
};
// Copy only direct INI files, never delete originals or overwrite destination files.
inline void copyIniFiles(const fs::path& from, const fs::path& to, CopyResult& result) {
    std::error_code ec;
    if (sameDirectory(from, to)) return;
    if (!isDirectory(from) || !isDirectory(to)) { ++result.failed; return; }
    fs::directory_iterator it(from, ec), end;
    if (ec) { ++result.failed; return; }
    while (it != end) {
        const auto entry = *it;
        if (isIni(entry.path())) {
            ec.clear();
            bool regular = entry.is_regular_file(ec);
            if (ec) ++result.failed;
            else if (regular) {
                ec.clear();
                bool copied = fs::copy_file(entry.path(), to / entry.path().filename(), fs::copy_options::skip_existing, ec);
                if (ec) ++result.failed;
                else if (copied) ++result.copied;
                else ++result.skipped;
            }
        }
        ec.clear();
        it.increment(ec);
        if (ec) { ++result.failed; break; }
    }
}
inline CopyResult copyProfiles(const fs::path& from, const fs::path& to) {
    CopyResult result;
    if (sameDirectory(from, to)) return result;
    if (!isDirectory(from) || !isDirectory(to)) { ++result.failed; return result; }
    copyIniFiles(from, to, result);
    auto oldCars = carsFolder(from);
    std::error_code ec;
    auto state = fs::status(oldCars, ec);
    // A folder without any saved car profiles is normal.
    if (state.type() == fs::file_type::not_found) return result;
    if (ec || !fs::is_directory(state)) { ++result.failed; return result; }
    auto newCars = carsFolder(to);
    if (!isDirectory(newCars)) {
        ec.clear();
        fs::create_directory(newCars, ec);
        if (ec || !isDirectory(newCars)) { ++result.failed; return result; }
    }
    copyIniFiles(oldCars, newCars, result);
    return result;
}
}
