#include "heal_common.h"
#include "heal_memory.h"
#include "heal_overlay.h"

namespace {

heal::Log g_log;
heal::Config g_config;
HMODULE g_self = nullptr;
HANDLE g_thread = nullptr;
std::atomic<bool> g_enabled{true};
std::atomic<bool> g_stopping{false};
uintptr_t g_player_slot = 0;
heal::Layout g_layout{};
bool g_have_layout = false;
int g_hotkey = VK_F8;
bool g_key_down = false;
heal::overlay::Shared g_ovshared;
ULONGLONG g_last_scan_log = 0;

bool game_is_foreground() {
    HWND hwnd = GetForegroundWindow();
    if (!hwnd) return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    return pid == GetCurrentProcessId();
}

uintptr_t read_player(uintptr_t base) {
    uint64_t player = 0;
    if (!heal::read_mem(GetCurrentProcess(), base + g_player_slot, &player, sizeof(player))) return 0;
    return static_cast<uintptr_t>(player);
}

void log_values(const char* prefix, float red, float blue, float heal, float cost) {
    char line[256]{};
    std::snprintf(line, sizeof(line), "%s red=%.5f blue=%.5f heal=%.5f cost=%.5f layout=%s",
                  prefix, red, blue, heal, cost, g_layout.name ? g_layout.name : "?");
    g_log.write(line);
}

void cast_heal(uintptr_t base) {
    const ULONGLONG now = GetTickCount64();
    const ULONGLONG last_cast = g_ovshared.last_cast.load();
    if (g_config.cooldown_ms > 0 && last_cast != 0 && now - last_cast < static_cast<ULONGLONG>(g_config.cooldown_ms)) return;

    uintptr_t player = read_player(base);
    if (!player || !heal::valid_player(GetCurrentProcess(), player, g_layout)) {
        g_have_layout = false;
        g_ovshared.lost();
        g_log.write("player pointer became invalid; rescanning");
        return;
    }

    float red = 0.0f, blue = 0.0f;
    if (!heal::read_float(GetCurrentProcess(), player + g_layout.red, red) ||
        !heal::read_float(GetCurrentProcess(), player + g_layout.blue, blue)) {
        g_log.write("could not read health/focus");
        return;
    }

    if (red <= g_config.dead_threshold) {
        log_values("refused: dead", red, blue, g_config.heal_amount, g_config.focus_cost);
        return;
    }
    if (red >= g_config.red_max - 0.00001f) {
        log_values("refused: full", red, blue, g_config.heal_amount, g_config.focus_cost);
        return;
    }

    float heal = g_config.heal_amount;
    float cost = g_config.focus_cost;
    if (blue + 0.000001f < g_config.focus_cost) {
        if (!g_config.partial_cast || blue <= 0.000001f) {
            log_values("refused: focus", red, blue, g_config.heal_amount, g_config.focus_cost);
            return;
        }
        cost = blue;
        heal = g_config.heal_amount * (blue / g_config.focus_cost);
    }

    if (g_config.probe_only) {
        log_values("probe", red, blue, heal, cost);
        return;
    }

    const float new_red = std::min(g_config.red_max, red + heal);
    const float new_blue = std::max(0.0f, blue - cost);
    if (!heal::write_float(GetCurrentProcess(), player + g_layout.red, new_red)) {
        g_log.write("failed to write red health");
        return;
    }
    if (!heal::write_float(GetCurrentProcess(), player + g_layout.blue, new_blue)) {
        g_log.write("failed to write focus");
        return;
    }

    g_ovshared.last_cast.store(now);
    log_values("cast", new_red, new_blue, heal, cost);
}

DWORD WINAPI worker_thread(LPVOID) {
    g_log.open(heal::appdata_dir() / L"heal_spell.log");
    g_log.write("heal_spell loaded");
    g_config = heal::load_config(heal::module_dir(g_self) / L"config.json", g_log);
    g_hotkey = heal::vk_from_name(g_config.hotkey);
    {
        char line[192]{};
        std::snprintf(line, sizeof(line), "config hotkey=%s heal=%.4f focus=%.4f cooldown=%d probe=%d overlay=%d partial=%d",
                      g_config.hotkey.c_str(), g_config.heal_amount, g_config.focus_cost,
                      g_config.cooldown_ms, g_config.probe_only ? 1 : 0, g_config.overlay ? 1 : 0,
                      g_config.partial_cast ? 1 : 0);
        g_log.write(line);
    }
    heal::overlay::start(&g_config, &g_ovshared, &g_log);

    wchar_t event_name[96]{};
    std::swprintf(event_name, 96, L"Local\\ExanimaHealReady-%lu", GetCurrentProcessId());
    HANDLE ready = CreateEventW(nullptr, TRUE, FALSE, event_name);
    if (ready) SetEvent(ready);
    else g_log.write("could not create readiness event");

    const uintptr_t base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    while (!g_stopping.load()) {
        if (!g_enabled.load()) {
            Sleep(50);
            continue;
        }

        const ULONGLONG now = GetTickCount64();
        heal::overlay::poll_install();
        if (g_ovshared.pending_click.exchange(false)) cast_heal(base);
        if (!g_have_layout) {
            if (g_last_scan_log == 0 || now - g_last_scan_log > 5000) {
                std::string reason;
                heal::PlayerScan scan = heal::scan_player(GetCurrentProcess(), base, reason);
                if (scan.ok) {
                    g_player_slot = scan.slot - base;
                    g_layout = scan.layout;
                    g_have_layout = true;
                    g_ovshared.locate(scan.slot, scan.layout);
                    char line[192]{};
                    std::snprintf(line, sizeof(line), "player located slot=0x%llX red=0x%X blue=0x%X layout=%s",
                                  static_cast<unsigned long long>(scan.slot), scan.layout.red, scan.layout.blue, scan.layout.name);
                    g_log.write(line);
                } else {
                    g_log.write("player not ready: " + reason);
                }
                g_last_scan_log = now;
            }
            Sleep(100);
            continue;
        }

        if (game_is_foreground()) {
            bool down = (GetAsyncKeyState(g_hotkey) & 0x8000) != 0;
            if (down && !g_key_down) {
                cast_heal(base);
            }
            g_key_down = down;
        } else {
            g_key_down = false;
        }

        Sleep(10);
    }

    heal::overlay::stop();
    if (ready) CloseHandle(ready);
    g_log.write("heal_spell stopping");
    return 0;
}

} // namespace

extern "C" __declspec(dllexport) void enable() {
    g_enabled.store(true);
}

extern "C" __declspec(dllexport) void disable() {
    g_enabled.store(false);
}

extern "C" __declspec(dllexport) void heal_now() {
    const uintptr_t base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    if (g_have_layout) cast_heal(base);
}

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_self = module;
        DisableThreadLibraryCalls(module);
        g_thread = CreateThread(nullptr, 0, worker_thread, nullptr, 0, nullptr);
        if (g_thread) CloseHandle(g_thread);
    } else if (reason == DLL_PROCESS_DETACH) {
        g_stopping.store(true);
    }
    return TRUE;
}
