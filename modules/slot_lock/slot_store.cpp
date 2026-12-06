#include "modules/slot_lock/slot_store.h"

#include "core/ecs.h"
#include "core/log.h"

#include <windows.h>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <sstream>
#include <vector>

namespace eqol::slot_lock {

namespace {

std::string EscapeJson(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 4);
    for (char c : s) {
        if (c == '\\' || c == '"') out.push_back('\\');
        out.push_back(c);
    }
    return out;
}

bool ReadWholeFile(const std::wstring& path, std::string& out) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;

    LARGE_INTEGER sz{};
    if (!GetFileSizeEx(h, &sz) || sz.QuadPart <= 0 || sz.QuadPart > 16 * 1024 * 1024) {
        CloseHandle(h);
        return false;
    }
    out.resize(static_cast<size_t>(sz.QuadPart));
    DWORD read = 0;
    BOOL ok = ReadFile(h, out.data(), static_cast<DWORD>(out.size()), &read, nullptr);
    CloseHandle(h);
    if (!ok) return false;
    out.resize(read);
    return true;
}

bool WriteFileAtomic(const std::wstring& path, const std::string& content) {
    std::wstring tmp = path + L".tmp";
    HANDLE h = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;

    DWORD written = 0;
    BOOL ok = WriteFile(h, content.data(), static_cast<DWORD>(content.size()), &written, nullptr);
    FlushFileBuffers(h);
    CloseHandle(h);
    if (!ok || written != content.size()) {
        DeleteFileW(tmp.c_str());
        return false;
    }
    return MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
}

// Minimal, strict JSON parser for our flat `"slots": { "key": 12345, ... }` object.
bool ParseSlotLocksJson(const std::string& text, std::unordered_map<std::string, uint32_t>& out) {
    out.clear();
    size_t pos = text.find("\"slots\"");
    if (pos == std::string::npos) return true;
    pos = text.find('{', pos);
    if (pos == std::string::npos) return false;
    ++pos;

    while (pos < text.size()) {
        while (pos < text.size() && (std::isspace(static_cast<unsigned char>(text[pos])) || text[pos] == ',')) ++pos;
        if (pos >= text.size() || text[pos] == '}') break;
        if (text[pos] != '"') break;
        ++pos;

        std::string key;
        while (pos < text.size() && text[pos] != '"') {
            if (text[pos] == '\\' && pos + 1 < text.size()) ++pos;
            key.push_back(text[pos++]);
        }
        if (pos >= text.size() || text[pos] != '"') break;
        ++pos;

        while (pos < text.size() && std::isspace(static_cast<unsigned char>(text[pos]))) ++pos;
        if (pos >= text.size() || text[pos] != ':') break;
        ++pos;
        while (pos < text.size() && std::isspace(static_cast<unsigned char>(text[pos]))) ++pos;

        char* endPtr = nullptr;
        unsigned long val = std::strtoul(text.c_str() + pos, &endPtr, 10);
        if (!endPtr || endPtr == text.c_str() + pos) break;
        pos = static_cast<size_t>(endPtr - text.c_str());

        if (!key.empty() && val != 0) {
            out[key] = static_cast<uint32_t>(val);
        }
    }
    return true;
}

} // namespace

SlotStore& SlotStore::Instance() {
    static SlotStore store;
    return store;
}

bool SlotStore::Load(const std::wstring& jsonPath) {
    AcquireSRWLockExclusive(&lock_);
    filePath_ = jsonPath;
    persistentLocks_.clear();
    runtimeBindings_.clear();

    std::string raw;
    if (ReadWholeFile(filePath_, raw)) {
        if (ParseSlotLocksJson(raw, persistentLocks_)) {
            log::Info("SlotStore: loaded %zu persistent slot reservation(s)", persistentLocks_.size());
        } else {
            log::Warn("SlotStore: failed to parse existing slot_locks.json; starting empty");
        }
    } else {
        log::Info("SlotStore: no existing slot_locks.json (will create on first lock)");
    }

    ReleaseSRWLockExclusive(&lock_);
    return true;
}

bool SlotStore::SaveUnlocked() {
    if (filePath_.empty()) return false;

    std::vector<std::pair<std::string, uint32_t>> sorted(persistentLocks_.begin(), persistentLocks_.end());
    std::sort(sorted.begin(), sorted.end(), [](const auto& a, const auto& b) { return a.first < b.first; });

    std::ostringstream oss;
    oss << "{\n";
    oss << "  \"version\": 1,\n";
    oss << "  \"slots\": {\n";
    for (size_t i = 0; i < sorted.size(); ++i) {
        oss << "    \"" << EscapeJson(sorted[i].first) << "\": " << sorted[i].second;
        if (i + 1 < sorted.size()) oss << ",";
        oss << "\n";
    }
    oss << "  }\n";
    oss << "}\n";

    return WriteFileAtomic(filePath_, oss.str());
}

bool SlotStore::Save() {
    AcquireSRWLockExclusive(&lock_);
    bool ok = SaveUnlocked();
    ReleaseSRWLockExclusive(&lock_);
    return ok;
}

void SlotStore::RegisterWorld(uint8_t* world) {
    if (!world) return;

    // Fast read-only check first to avoid exclusive lock contention.
    AcquireSRWLockShared(&lock_);
    for (uint8_t* w : worlds_) {
        if (w == world) {
            ReleaseSRWLockShared(&lock_);
            return;
        }
    }
    ReleaseSRWLockShared(&lock_);

    AcquireSRWLockExclusive(&lock_);
    for (uint8_t* w : worlds_) {
        if (w == world) {
            ReleaseSRWLockExclusive(&lock_);
            return;
        }
    }
    // Shift new world to front (most recently active) and clear stale runtime entity bindings.
    for (size_t i = kMaxWorlds - 1; i > 0; --i) {
        worlds_[i] = worlds_[i - 1];
    }
    worlds_[0] = world;
    runtimeBindings_.clear();
    log::Info("SlotStore: registered active ECS world %p (cleared runtime slot cache)", world);
    ReleaseSRWLockExclusive(&lock_);
}

void SlotStore::ClearRuntimeCache() {
    AcquireSRWLockExclusive(&lock_);
    runtimeBindings_.clear();
    ReleaseSRWLockExclusive(&lock_);
}

size_t SlotStore::GetPersistentCount() const {
    AcquireSRWLockShared(&lock_);
    size_t n = persistentLocks_.size();
    ReleaseSRWLockShared(&lock_);
    return n;
}

bool SlotStore::TryResolveSlotLocked(
    uint8_t* worldHint,
    uint32_t chunkEntityId,
    uint8_t slotIndex,
    const void* playerEquipOpt,
    std::string& outKey,
    bool& outIsPlayer
) {
    if (worldHint) {
        auto id = ecs::ResolvePersistentSlot(worldHint, chunkEntityId, slotIndex, playerEquipOpt);
        if (id.valid) {
            outKey = std::move(id.persistentKey);
            outIsPlayer = id.isPlayer;
            return true;
        }
    }

    for (uint8_t* w : worlds_) {
        if (!w || w == worldHint) continue;
        auto id = ecs::ResolvePersistentSlot(w, chunkEntityId, slotIndex, nullptr);
        if (id.valid) {
            outKey = std::move(id.persistentKey);
            outIsPlayer = id.isPlayer;
            return true;
        }
    }

    return false;
}

bool SlotStore::IsSlotLocked(
    uint8_t* worldHint,
    uint32_t chunkEntityId,
    uint8_t slotIndex,
    uint32_t* outPinnedItemId,
    bool* outIsPlayer,
    const void* playerEquipOpt
) {
    if (chunkEntityId == 0 || slotIndex >= 8) return false;
    const uint64_t key = PackSlotKey(chunkEntityId, slotIndex);

    // Fast path under shared lock.
    AcquireSRWLockShared(&lock_);
    if (persistentLocks_.empty()) {
        ReleaseSRWLockShared(&lock_);
        return false;
    }
    auto it = runtimeBindings_.find(key);
    if (it != runtimeBindings_.end()) {
        auto pit = persistentLocks_.find(it->second.persistentKey);
        bool locked = (pit != persistentLocks_.end() && pit->second != 0);
        if (locked) {
            if (outPinnedItemId) *outPinnedItemId = pit->second;
            if (outIsPlayer) *outIsPlayer = it->second.isPlayer;
        }
        ReleaseSRWLockShared(&lock_);
        return locked;
    }
    ReleaseSRWLockShared(&lock_);

    // Cache miss: resolve using worlds in canonical order outside exclusive lock, then cache binding.
    // IMPORTANT: Always check worlds_[0], worlds_[1], ... FIRST (same canonical order as ToggleSlot
    // and LookupForUi), appending worldHint only if it is not already in worlds_. This guarantees
    // UI and server inv-actions resolve identical persistent keys after a restart.
    uint8_t* candidates[kMaxWorlds + 1]{};
    size_t candCount = 0;
    bool hintSeen = (worldHint == nullptr);
    AcquireSRWLockShared(&lock_);
    for (uint8_t* w : worlds_) {
        if (w && candCount < kMaxWorlds + 1) {
            candidates[candCount++] = w;
            if (w == worldHint) hintSeen = true;
        }
    }
    ReleaseSRWLockShared(&lock_);
    if (!hintSeen && candCount < kMaxWorlds + 1) {
        candidates[candCount++] = worldHint;
    }

    struct ResolvedCand {
        std::string key;
        bool isPlayer = false;
        uint8_t* world = nullptr;
    };
    ResolvedCand resolvedList[kMaxWorlds + 1]{};
    size_t resolvedCount = 0;

    // Try canonical primary world first.
    if (candCount > 0) {
        auto id0 = ecs::ResolvePersistentSlot(
            candidates[0], chunkEntityId, slotIndex, (candidates[0] == worldHint) ? playerEquipOpt : nullptr
        );
        if (id0.valid) {
            resolvedList[resolvedCount++] = ResolvedCand{std::move(id0.persistentKey), id0.isPlayer, candidates[0]};
        }
    }

    // Fast check: if canonical world already resolved to a known lock, no need to probe secondary worlds.
    bool primaryIsLocked = false;
    if (resolvedCount > 0) {
        AcquireSRWLockShared(&lock_);
        auto pit = persistentLocks_.find(resolvedList[0].key);
        primaryIsLocked = (pit != persistentLocks_.end() && pit->second != 0);
        ReleaseSRWLockShared(&lock_);
    }

    // If canonical world failed to resolve (e.g. out-of-range Magic Chest only loaded on server world)
    // OR didn't match an existing lock, also check secondary candidate worlds so world registration
    // order changes can never orphan a saved reservation.
    if (!primaryIsLocked && candCount > 1) {
        for (size_t i = 1; i < candCount; ++i) {
            auto id = ecs::ResolvePersistentSlot(
                candidates[i], chunkEntityId, slotIndex, (candidates[i] == worldHint) ? playerEquipOpt : nullptr
            );
            if (!id.valid) continue;

            bool duplicate = false;
            for (size_t j = 0; j < resolvedCount; ++j) {
                if (resolvedList[j].key == id.persistentKey) {
                    duplicate = true;
                    break;
                }
            }
            if (!duplicate) {
                if (resolvedCount > 0) {
                    static bool s_loggedDivergence = false;
                    if (!s_loggedDivergence) {
                        s_loggedDivergence = true;
                        log::Info(
                            "SlotStore: world key divergence detected for chunk=%u idx=%u: world %p -> '%s' vs world %p -> '%s' (using canonical/locked match)",
                            chunkEntityId,
                            static_cast<unsigned>(slotIndex),
                            resolvedList[0].world,
                            resolvedList[0].key.c_str(),
                            candidates[i],
                            id.persistentKey.c_str()
                        );
                    }
                }
                resolvedList[resolvedCount++] = ResolvedCand{std::move(id.persistentKey), id.isPlayer, candidates[i]};
            }
        }
    }

    if (resolvedCount == 0) {
        // Fallback: check session-only runtime key if world couldn't resolve transform yet.
        char fallback[48];
        std::snprintf(fallback, sizeof(fallback), "runtime:%u:%u", chunkEntityId, static_cast<unsigned>(slotIndex));
        AcquireSRWLockShared(&lock_);
        auto pit = persistentLocks_.find(fallback);
        bool locked = (pit != persistentLocks_.end() && pit->second != 0);
        if (locked) {
            if (outPinnedItemId) *outPinnedItemId = pit->second;
            if (outIsPlayer) *outIsPlayer = false;
        }
        ReleaseSRWLockShared(&lock_);
        return locked;
    }

    AcquireSRWLockExclusive(&lock_);
    size_t chosen = 0;
    auto pit = persistentLocks_.end();
    for (size_t i = 0; i < resolvedCount; ++i) {
        auto found = persistentLocks_.find(resolvedList[i].key);
        if (found != persistentLocks_.end() && found->second != 0) {
            chosen = i;
            pit = found;
            break;
        }
    }
    runtimeBindings_[key] = CachedBinding{resolvedList[chosen].key, resolvedList[chosen].isPlayer};
    bool locked = (pit != persistentLocks_.end() && pit->second != 0);
    if (locked) {
        if (outPinnedItemId) *outPinnedItemId = pit->second;
        if (outIsPlayer) *outIsPlayer = resolvedList[chosen].isPlayer;
    }
    ReleaseSRWLockExclusive(&lock_);
    return locked;
}

bool SlotStore::LookupForUi(uint32_t chunkEntityId, uint8_t slotIndex, uint32_t& outPinnedItemId) {
    return IsSlotLocked(nullptr, chunkEntityId, slotIndex, &outPinnedItemId, nullptr, nullptr);
}

ToggleResult SlotStore::ToggleSlot(uint32_t chunkEntityId, uint8_t slotIndex, uint32_t currentItemId) {
    ToggleResult res{};
    if (chunkEntityId == 0 || slotIndex >= 8) return res;

    // Snapshot candidate worlds under shared lock in canonical order.
    uint8_t* candidates[kMaxWorlds]{};
    size_t candCount = 0;
    AcquireSRWLockShared(&lock_);
    for (uint8_t* w : worlds_) {
        if (w) candidates[candCount++] = w;
    }
    ReleaseSRWLockShared(&lock_);

    std::string pkey;
    bool isPlayer = false;
    std::vector<std::string> altKeys;
    for (size_t i = 0; i < candCount; ++i) {
        auto id = ecs::ResolvePersistentSlot(candidates[i], chunkEntityId, slotIndex, nullptr);
        if (!id.valid) continue;
        if (pkey.empty()) {
            pkey = std::move(id.persistentKey);
            isPlayer = id.isPlayer;
        } else if (id.persistentKey != pkey) {
            altKeys.push_back(std::move(id.persistentKey));
        }
    }

    if (pkey.empty()) {
        // Fallback if world pointer wasn't seen yet (still works for current session!).
        char buf[48];
        std::snprintf(buf, sizeof(buf), "runtime:%u:%u", chunkEntityId, static_cast<unsigned>(slotIndex));
        pkey = buf;
        log::Warn("SlotStore: toggling slot (%u, %u) with runtime-only key (world not resolved yet)", chunkEntityId, slotIndex);
    }

    const uint64_t rkey = PackSlotKey(chunkEntityId, slotIndex);
    char runtimeFallbackBuf[48];
    std::snprintf(runtimeFallbackBuf, sizeof(runtimeFallbackBuf), "runtime:%u:%u", chunkEntityId, static_cast<unsigned>(slotIndex));
    const std::string runtimeFallbackKey(runtimeFallbackBuf);

    AcquireSRWLockExclusive(&lock_);
    std::string prevBoundKey;
    auto bindIt = runtimeBindings_.find(rkey);
    if (bindIt != runtimeBindings_.end()) {
        prevBoundKey = bindIt->second.persistentKey;
    }
    runtimeBindings_[rkey] = CachedBinding{pkey, isPlayer};

    // Check primary key, any alternate world key, previously cached key, and runtime fallback key.
    auto it = persistentLocks_.find(pkey);
    if (it == persistentLocks_.end()) {
        for (const auto& ak : altKeys) {
            auto ait = persistentLocks_.find(ak);
            if (ait != persistentLocks_.end()) {
                it = ait;
                break;
            }
        }
    }
    if (it == persistentLocks_.end() && !prevBoundKey.empty() && prevBoundKey != pkey) {
        it = persistentLocks_.find(prevBoundKey);
    }
    if (it == persistentLocks_.end() && runtimeFallbackKey != pkey) {
        it = persistentLocks_.find(runtimeFallbackKey);
    }

    if (it != persistentLocks_.end()) {
        // Already locked -> UNLOCK (works whether occupied, empty, or holding a manually placed item).
        uint32_t oldItem = it->second;
        std::string removedKey = it->first;
        persistentLocks_.erase(it);
        // Clean up any stale alias for the same slot as well.
        if (removedKey != pkey) persistentLocks_.erase(pkey);
        for (const auto& ak : altKeys) {
            if (ak != removedKey) persistentLocks_.erase(ak);
        }
        if (removedKey != runtimeFallbackKey) persistentLocks_.erase(runtimeFallbackKey);
        if (!prevBoundKey.empty() && prevBoundKey != removedKey) persistentLocks_.erase(prevBoundKey);
        SaveUnlocked();
        res.changed = true;
        res.nowLocked = false;
        res.pinnedItemId = oldItem;
        res.persistentKey = removedKey;
    } else if (currentItemId != 0) {
        // Unlocked & non-empty -> LOCK/PIN to currentItemId!
        persistentLocks_[pkey] = currentItemId;
        SaveUnlocked();
        res.changed = true;
        res.nowLocked = true;
        res.pinnedItemId = currentItemId;
        res.persistentKey = pkey;
    }

    ReleaseSRWLockExclusive(&lock_);
    return res;
}

} // namespace eqol::slot_lock
