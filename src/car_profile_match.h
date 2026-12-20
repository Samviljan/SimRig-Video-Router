// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Samviljan
#pragma once
#include "car_info.h"
#include "profile_paths.h"
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace svr::profiles {
// Match full model names or SDK paths exactly after removing ASCII punctuation
// and folding ASCII case. No substring / approximate matches between cars.
inline std::string modelKey(std::string_view text) {
    std::string key;
    for (unsigned char ch : text) {
        if (ch >= 'A' && ch <= 'Z') key.push_back(static_cast<char>(ch - 'A' + 'a'));
        else if ((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch >= 128)
            key.push_back(static_cast<char>(ch));
    }
    return key;
}
struct Candidate {
    fs::path file;
    std::optional<int> storedId; // absent: old manual profile; -1: malformed ID
    bool canonicalFolder = false;
};
inline int matchRank(const Candidate& c, const svr::CarInfo& car) {
    if (car.id < 0 || !isIni(c.file)) return 0;
    const auto key = modelKey(c.file.stem().u8string());
    if (key == "default" || key.empty()) return 0;
    if (c.storedId && *c.storedId != car.id) return 0;
    const auto expected = "iracing" + std::to_string(car.id);
    // Reserve numeric iRacing filenames for the indicated ID, even if renamed
    // or if the contents contradict the name. Never load a different car's ID.
    constexpr std::string_view prefix = "iracing";
    if (key.compare(0, prefix.size(), prefix) == 0 && key.size() > prefix.size()) {
        const auto suffix = key.substr(prefix.size());
        bool numeric = suffix.find_first_not_of("0123456789") == std::string::npos;
        if (numeric) return key == expected ? (c.canonicalFolder ? 4 : 3) : 0;
    }
    if (c.storedId) return 2;
    const auto name = modelKey(car.name);
    const auto fullPath = modelKey(car.path);
    const auto pos = car.path.find_last_of("/\\");
    const auto leaf = modelKey(pos == std::string::npos ? car.path : car.path.substr(pos + 1));
    if ((!name.empty() && key == name) || (!fullPath.empty() && key == fullPath) ||
        (leaf.size() >= 4 && key == leaf)) return 1;
    return 0;
}
enum class MatchState { Missing, Unique, Ambiguous };
struct Match {
    MatchState state = MatchState::Missing;
    fs::path file;
};
inline Match chooseMatch(const std::vector<Candidate>& candidates, const svr::CarInfo& car) {
    Match result; int best = 0;
    for (const auto& candidate : candidates) {
        const int rank = matchRank(candidate, car);
        if (!rank || rank < best) continue;
        if (rank > best) { best = rank; result = {MatchState::Unique, candidate.file}; }
        else if (candidate.file != result.file) result = {MatchState::Ambiguous, {}};
    }
    return result;
}
// The resolver scans only the selected directory and its cars subfolder.
// Metadata reading is injected so the same path lookup is tested independently
// of the Windows INI API. A complete, successful scan is required for fallback
// matching; otherwise ambiguity cannot be ruled out.
template<class ReadId>
inline void collectProfiles(const fs::path& dir, bool cars, ReadId& readId,
                            std::vector<Candidate>& result, bool& failed) {
    std::error_code ec;
    const auto state = fs::status(dir, ec);
    if (state.type() == fs::file_type::not_found && cars) return;
    if (ec || !fs::is_directory(state)) { failed = true; return; }
    fs::directory_iterator it(dir, ec), end;
    if (ec) { failed = true; return; }
    while (it != end) {
        const auto entry = *it;
        if (isIni(entry.path()) && modelKey(entry.path().stem().u8string()) != "default") {
            ec.clear();
            const bool regular = entry.is_regular_file(ec);
            if (ec) failed = true;
            else if (regular) result.push_back({entry.path(), readId(entry.path()), cars});
        }
        ec.clear(); it.increment(ec);
        if (ec) { failed = true; break; }
    }
}
template<class ReadId>
inline Match resolveProfile(const fs::path& root, const svr::CarInfo& car, ReadId readId, bool& failed) {
    failed = false;
    if (root.empty() || car.id < 0) return {};
    const auto canonical = carFile(root, car.id);
    std::error_code ec;
    if (fs::is_regular_file(canonical, ec)) {
        const Candidate c{canonical,readId(canonical),true};
        if (matchRank(c,car) > 0) return {MatchState::Unique,canonical};
    }
    std::vector<Candidate> candidates;
    collectProfiles(root,false,readId,candidates,failed);
    collectProfiles(carsFolder(root),true,readId,candidates,failed);
    return chooseMatch(candidates,car);
}
// Only a successful load or a deliberate manual choice settles a car. Missing,
// ambiguous and invalid files get retried, but a successful load is not repeated
// every timer tick (which would undo a user's live image adjustments).
class AutoSelection {
    int car_ = -1;
    bool settled_ = false;
    std::uint64_t retryAt_ = 0;
public:
    void reset() { car_ = -1; settled_ = false; retryAt_ = 0; }
    void observe(int id) {
        if (car_ != id) { reset(); car_ = id; }
    }
    bool shouldAttempt(int id, std::uint64_t now) {
        observe(id);
        return id >= 0 && !settled_ && now >= retryAt_;
    }
    void attempted(std::uint64_t now) { retryAt_ = now + 5000; }
    void settle(int id) { observe(id); settled_ = id >= 0; }
};
}
