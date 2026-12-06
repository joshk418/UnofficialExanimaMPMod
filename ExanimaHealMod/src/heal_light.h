#pragma once
#include "heal_common.h"
#include "heal_memory.h"
#include <cstring>
#include <unordered_map>
#include <unordered_set>

namespace heal::light {

enum class Mode { Off, Screen };

inline Mode mode_from_string(std::string name) {
    for (char& c : name) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (name == "screen") return Mode::Screen;
    return Mode::Off;
}

inline bool readable_protect(DWORD protect) {
    if (protect & PAGE_GUARD) return false;
    return (protect & (PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY |
                       PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) != 0;
}

template <typename Fn>
inline void walk_regions(HANDLE process, Fn&& fn) {
    SYSTEM_INFO si{};
    GetSystemInfo(&si);
    const uintptr_t max_addr = reinterpret_cast<uintptr_t>(si.lpMaximumApplicationAddress);
    uintptr_t address = 0;
    while (address < max_addr) {
        MEMORY_BASIC_INFORMATION mbi{};
        if (VirtualQueryEx(process, reinterpret_cast<LPCVOID>(address), &mbi, sizeof(mbi)) != sizeof(mbi)) break;
        const uintptr_t next = reinterpret_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
        if (next <= address) break;
        if (mbi.State == MEM_COMMIT && readable_protect(mbi.Protect)) fn(mbi);
        address = next;
    }
}

inline bool ident_char(unsigned char c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
}

struct NameHit {
    uintptr_t address = 0;
    const char* name = nullptr;
};

struct SlotHit {
    uintptr_t slot = 0;
    size_t name_index = 0;
    bool short_string = false;
};

struct Window {
    uintptr_t start = 0;
    uintptr_t end = 0;
    size_t name_index = 0;
};

inline std::vector<NameHit> find_class_names(HANDLE process, uintptr_t base, Log& log) {
    static const char* const names[] = {"TLightSource", "TLightListItem", "TLightAlias", "TALight", "TVoxelLight",
                                        "TInventory", "TItemFactory", "TSpawnItem", "TLoadedItem", "TUserItem",
                                        "TGameItemRef", "TItemIDList"};
    std::vector<NameHit> found;
    MODULEINFO info{};
    if (!GetModuleInformation(process, reinterpret_cast<HMODULE>(base), &info, sizeof(info)) || info.SizeOfImage == 0) {
        log.write("light-probe: module info failed");
        return found;
    }
    constexpr size_t chunk = 1u << 20;
    std::vector<unsigned char> buf(chunk);
    walk_regions(process, [&](const MEMORY_BASIC_INFORMATION& mbi) {
        if (mbi.Type != MEM_IMAGE || reinterpret_cast<uintptr_t>(mbi.AllocationBase) != base) return;
        for (size_t off = 0; off < mbi.RegionSize; off += chunk) {
            const size_t len = std::min<size_t>(chunk, mbi.RegionSize - off);
            const uintptr_t at = reinterpret_cast<uintptr_t>(mbi.BaseAddress) + off;
            if (!heal::read_mem(process, at, buf.data(), len)) continue;
            for (const char* name : names) {
                const size_t nlen = std::strlen(name);
                for (size_t i = 0; i + nlen < len; ++i) {
                    if (std::memcmp(buf.data() + i, name, nlen) != 0) continue;
                    if (ident_char(buf[i + nlen])) continue;
                    found.push_back({at + i, name});
                }
            }
        }
    });
    return found;
}

// Delphi vmt metadata (name slot, parent, self pointer) sits before the method
// table; instances begin with a pointer into that block. The exact delta varies
// by compiler, so count every candidate qword in a window after each name slot.
constexpr uintptr_t window_after_slot = 0x200;

inline std::vector<SlotHit> find_name_slots(HANDLE process, const std::vector<NameHit>& names, uintptr_t base) {
    std::vector<SlotHit> slots;
    std::unordered_set<uint64_t> targets;
    for (size_t i = 0; i < names.size(); ++i) {
        targets.insert(static_cast<uint64_t>(names[i].address));
        targets.insert(static_cast<uint64_t>(names[i].address - 1));
    }
    constexpr size_t chunk = 1u << 20;
    std::vector<unsigned char> buf(chunk);
    walk_regions(process, [&](const MEMORY_BASIC_INFORMATION& mbi) {
        if (mbi.Type != MEM_IMAGE || reinterpret_cast<uintptr_t>(mbi.AllocationBase) != base) return;
        for (size_t off = 0; off < mbi.RegionSize; off += chunk) {
            const size_t len = std::min<size_t>(chunk, mbi.RegionSize - off);
            const uintptr_t at = reinterpret_cast<uintptr_t>(mbi.BaseAddress) + off;
            if (!heal::read_mem(process, at, buf.data(), len)) continue;
            for (size_t i = 0; i + sizeof(uint64_t) <= len; i += sizeof(uint64_t)) {
                uint64_t v = 0;
                std::memcpy(&v, buf.data() + i, sizeof(v));
                if (targets.count(v) == 0) continue;
                for (size_t n = 0; n < names.size(); ++n) {
                    if (v == static_cast<uint64_t>(names[n].address)) slots.push_back({at + i, n, false});
                    else if (v == static_cast<uint64_t>(names[n].address - 1)) slots.push_back({at + i, n, true});
                }
            }
        }
    });
    return slots;
}

inline std::vector<Window> build_windows(const std::vector<SlotHit>& slots) {
    std::vector<Window> windows;
    windows.reserve(slots.size());
    for (const SlotHit& s : slots) {
        windows.push_back({s.slot, s.slot + window_after_slot, s.name_index});
    }
    std::sort(windows.begin(), windows.end(), [](const Window& a, const Window& b) { return a.start < b.start; });
    return windows;
}

// One pass over all private memory: count qwords whose value lands inside a
// class metadata window. The value with the highest count is the vtable.
inline std::unordered_map<uint64_t, int> histogram_windows(HANDLE process, const std::vector<Window>& windows) {
    std::unordered_map<uint64_t, int> hist;
    if (windows.empty()) return hist;
    const uintptr_t lo = windows.front().start;
    const uintptr_t hi = windows.back().end;
    constexpr size_t chunk = 1u << 20;
    std::vector<unsigned char> buf(chunk);
    walk_regions(process, [&](const MEMORY_BASIC_INFORMATION& mbi) {
        if (mbi.Type != MEM_PRIVATE) return;
        for (size_t off = 0; off < mbi.RegionSize; off += chunk) {
            const size_t len = std::min<size_t>(chunk, mbi.RegionSize - off);
            const uintptr_t at = reinterpret_cast<uintptr_t>(mbi.BaseAddress) + off;
            if (!heal::read_mem(process, at, buf.data(), len)) continue;
            for (size_t i = 0; i + sizeof(uint64_t) <= len; i += sizeof(uint64_t)) {
                uint64_t v = 0;
                std::memcpy(&v, buf.data() + i, sizeof(v));
                if (v < static_cast<uint64_t>(lo) || v >= static_cast<uint64_t>(hi)) continue;
                auto it = std::upper_bound(windows.begin(), windows.end(), v,
                                           [](uint64_t value, const Window& w) { return value < w.start; });
                if (it == windows.begin()) continue;
                --it;
                if (v < static_cast<uint64_t>(it->end)) hist[v]++;
            }
        }
    });
    return hist;
}

inline std::vector<uintptr_t> find_instances(HANDLE process, uintptr_t vtable, size_t limit) {
    std::vector<uintptr_t> found;
    constexpr size_t chunk = 1u << 20;
    std::vector<unsigned char> buf(chunk);
    walk_regions(process, [&](const MEMORY_BASIC_INFORMATION& mbi) {
        if (mbi.Type != MEM_PRIVATE || found.size() >= limit) return;
        for (size_t off = 0; off < mbi.RegionSize && found.size() < limit; off += chunk) {
            const size_t len = std::min<size_t>(chunk, mbi.RegionSize - off);
            const uintptr_t at = reinterpret_cast<uintptr_t>(mbi.BaseAddress) + off;
            if (!heal::read_mem(process, at, buf.data(), len)) continue;
            for (size_t i = 0; i + sizeof(uint64_t) <= len && found.size() < limit; i += sizeof(uint64_t)) {
                uint64_t v = 0;
                std::memcpy(&v, buf.data() + i, sizeof(v));
                if (v == static_cast<uint64_t>(vtable)) found.push_back(at + i);
            }
        }
    });
    return found;
}

inline void hexdump(std::ofstream& out, HANDLE process, uintptr_t address, size_t size) {
    std::vector<unsigned char> buf(size);
    if (!heal::read_mem(process, address, buf.data(), buf.size())) {
        out << "  <unreadable>\n";
        return;
    }
    char line[192]{};
    for (size_t i = 0; i < buf.size(); i += 16) {
        std::snprintf(line, sizeof(line), "  %016llX ", static_cast<unsigned long long>(address + i));
        out << line;
        for (size_t j = 0; j < 16 && i + j < buf.size(); ++j) {
            std::snprintf(line, sizeof(line), "%02X ", buf[i + j]);
            out << line;
        }
        out << "\n";
    }
}

// Rip-relative LEA sites that reference a string: the code path around them
// manages the object light list ("Error expanding object light list.").
inline void find_string_xrefs(HANDLE process, uintptr_t base, const char* needle, std::ofstream& out) {
    std::vector<uintptr_t> needles;
    constexpr size_t chunk = 1u << 20;
    const size_t nlen = std::strlen(needle);
    std::vector<unsigned char> buf(chunk);
    walk_regions(process, [&](const MEMORY_BASIC_INFORMATION& mbi) {
        if (mbi.Type != MEM_IMAGE || reinterpret_cast<uintptr_t>(mbi.AllocationBase) != base) return;
        if ((mbi.Protect & (PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY)) == 0) return;
        for (size_t off = 0; off < mbi.RegionSize; off += chunk) {
            const size_t len = std::min<size_t>(chunk, mbi.RegionSize - off);
            const uintptr_t at = reinterpret_cast<uintptr_t>(mbi.BaseAddress) + off;
            if (!heal::read_mem(process, at, buf.data(), len)) continue;
            for (size_t i = 0; i + nlen + 1 <= len; ++i) {
                if (std::memcmp(buf.data() + i, needle, nlen) != 0) continue;
                if (ident_char(buf[i + nlen])) continue;
                needles.push_back(at + i);
            }
        }
    });
    if (needles.empty()) return;
    out << "xrefs to \"" << needle << "\" (string at";
    for (uintptr_t n : needles) out << " 0x" << std::hex << n << std::dec;
    out << ")\n";
    std::sort(needles.begin(), needles.end());
    walk_regions(process, [&](const MEMORY_BASIC_INFORMATION& mbi) {
        if (mbi.Type != MEM_IMAGE || reinterpret_cast<uintptr_t>(mbi.AllocationBase) != base) return;
        if ((mbi.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) == 0) return;
        for (size_t off = 0; off < mbi.RegionSize; off += chunk) {
            const size_t len = std::min<size_t>(chunk, mbi.RegionSize - off);
            const uintptr_t at = reinterpret_cast<uintptr_t>(mbi.BaseAddress) + off;
            if (!heal::read_mem(process, at, buf.data(), len)) continue;
            for (size_t i = 0; i + 7 <= len; ++i) {
                if (buf[i] != 0x48 || buf[i + 1] != 0x8D || (buf[i + 2] & 0xC7) != 0x05) continue;
                int32_t rel = 0;
                std::memcpy(&rel, buf.data() + i + 3, sizeof(rel));
                const uintptr_t target = at + i + 7 + static_cast<intptr_t>(rel);
                if (!std::binary_search(needles.begin(), needles.end(), target)) continue;
                out << "  lea at 0x" << std::hex << (at + i) << std::dec << " -> string\n";
                hexdump(out, process, at + i - 16, 80);
            }
        }
    });
}

// Two snapshots of the player struct; floats that moved a lot while the player
// walked between them are the position candidates the parasite mode needs.
inline void diff_moving_floats(HANDLE process, uintptr_t player, std::ofstream& out, Log& log) {
    constexpr size_t span_pre = 0x1400;
    constexpr size_t span_post = 0x1400;
    uintptr_t start = player - span_pre;
    size_t span = span_pre + span_post;
    std::vector<unsigned char> a(span);
    if (!heal::read_mem(process, start, a.data(), a.size())) {
        start = player;
        span = span_post;
        a.resize(span);
        if (!heal::read_mem(process, start, a.data(), a.size())) {
            log.write("light-probe: player region read failed");
            return;
        }
    }
    log.write("light-probe: snapshot 1 taken; walk around now");
    Sleep(1500);
    std::vector<unsigned char> b(span);
    if (!heal::read_mem(process, start, b.data(), b.size())) {
        log.write("light-probe: second player region read failed");
        return;
    }
    int shown = 0;
    std::vector<intptr_t> changed;
    for (size_t i = 0; i + sizeof(float) <= span; i += sizeof(float)) {
        const intptr_t off = static_cast<intptr_t>(start + i) - static_cast<intptr_t>(player);
        if (std::memcmp(a.data() + i, b.data() + i, sizeof(float)) != 0) changed.push_back(off);
        if (shown >= 40) continue;
        float fa = 0.0f;
        float fb = 0.0f;
        std::memcpy(&fa, a.data() + i, sizeof(fa));
        std::memcpy(&fb, b.data() + i, sizeof(fb));
        if (!std::isfinite(fa) || !std::isfinite(fb)) continue;
        if (std::fabs(fb - fa) <= 0.5f) continue;
        char line[160]{};
        std::snprintf(line, sizeof(line), "  moving float player%+lld: %.3f -> %.3f",
                      static_cast<long long>(off), fa, fb);
        out << line << "\n";
        ++shown;
    }
    // Any 4-byte change between the two snapshots: picking up, dropping or
    // equipping an item shows up here as inventory pointers and counters.
    char summary[96]{};
    std::snprintf(summary, sizeof(summary), "light-probe: %d moving floats, %zu changed words near the player",
                  shown, changed.size());
    log.write(summary);
    out << "  changed words (" << changed.size() << "):";
    for (size_t i = 0; i < changed.size() && i < 60; ++i) {
        out << " " << (changed[i] < 0 ? "-" : "+") << "0x" << std::hex
            << (changed[i] < 0 ? -static_cast<long long>(changed[i]) : static_cast<long long>(changed[i])) << std::dec;
    }
    out << "\n";
}

inline void run_probe(HANDLE process, uintptr_t base, uintptr_t player, Log& log) {
    const ULONGLONG t0 = GetTickCount64();
    std::ofstream out(heal::appdata_dir() / L"light_probe.txt", std::ios::app);
    if (!out) {
        log.write("light-probe: could not open light_probe.txt");
        return;
    }
    out << "---- " << heal::timestamp() << " ----\n";
    log.write("light-probe: started (details appended to %APPDATA%\\ExanimaHealMod\\light_probe.txt)");

    if (player) {
        out << "player struct movement diff:\n";
        diff_moving_floats(process, player, out, log);
    } else {
        log.write("light-probe: no player located; skipping movement diff");
    }

    const std::vector<NameHit> names = find_class_names(process, base, log);
    char line[128]{};
    std::snprintf(line, sizeof(line), "light-probe: %zu engine class names in module image", names.size());
    log.write(line);
    out << "class names:\n";
    for (const NameHit& n : names) {
        std::snprintf(line, sizeof(line), "  %s at 0x%llX", n.name, static_cast<unsigned long long>(n.address));
        out << line << "\n";
    }

    std::vector<SlotHit> slots;
    std::vector<Window> windows;
    std::unordered_map<uint64_t, int> hist;
    if (!names.empty()) {
        slots = find_name_slots(process, names, base);
        out << "name slots (vmtClassName candidates):\n";
        for (const SlotHit& s : slots) {
            std::snprintf(line, sizeof(line), "  0x%llX -> %s%s", static_cast<unsigned long long>(s.slot),
                          names[s.name_index].name, s.short_string ? " (short-string length byte)" : "");
            out << line << "\n";
        }
        std::snprintf(line, sizeof(line), "light-probe: %zu image slots reference the class names", slots.size());
        log.write(line);
        for (const SlotHit& s : slots) {
            out << "metadata block around slot 0x" << std::hex << s.slot << std::dec << " (" << names[s.name_index].name << ")\n";
            hexdump(out, process, s.slot > 0x40 ? s.slot - 0x40 : s.slot, window_after_slot + 0x40);
        }
        windows = build_windows(slots);
        log.write("light-probe: counting vtable candidates in private memory (this can take a while)");
        hist = histogram_windows(process, windows);
    }

    for (size_t n = 0; n < names.size(); ++n) {
        uintptr_t best = 0;
        int best_count = 0;
        for (const Window& w : windows) {
            if (w.name_index != n) continue;
            for (uintptr_t v = w.start; v < w.end; v += sizeof(uint64_t)) {
                auto it = hist.find(static_cast<uint64_t>(v));
                if (it == hist.end() || it->second <= best_count) continue;
                best = v;
                best_count = it->second;
            }
        }
        if (best_count < 8) continue;
        std::snprintf(line, sizeof(line), "light-probe: %s vtable 0x%llX instances=%d",
                      names[n].name, static_cast<unsigned long long>(best), best_count);
        log.write(line);
        out << "instances of " << names[n].name << " vtable 0x" << std::hex << best << std::dec << "\n";
        const std::vector<uintptr_t> instances = find_instances(process, best, 8);
        for (uintptr_t inst : instances) {
            out << "  instance at 0x" << std::hex << inst << std::dec << "\n";
            hexdump(out, process, inst, 0x80);
        }
    }

    out << "light list code references:\n";
    find_string_xrefs(process, base, "Error expanding object light list.", out);
    find_string_xrefs(process, base, "Error repacking lightlist pointers", out);

    std::snprintf(line, sizeof(line), "light-probe: done in %llu ms", GetTickCount64() - t0);
    log.write(line);
}

} // namespace heal::light
