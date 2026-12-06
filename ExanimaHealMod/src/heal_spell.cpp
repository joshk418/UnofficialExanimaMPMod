#include "heal_common.h"
#include "heal_light.h"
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
heal::light::Mode g_light_mode = heal::light::Mode::Off;
int g_light_hotkey = VK_F9;
bool g_light_key_down = false;
int g_probe_hotkey = VK_F10;
bool g_probe_key_down = false;
bool g_light_sticky = false;
std::atomic<bool> g_probe_running{false};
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

void cast_light(uintptr_t base) {
    const ULONGLONG now = GetTickCount64();
    uintptr_t player = read_player(base);
    if (!player || !heal::valid_player(GetCurrentProcess(), player, g_layout)) {
        g_have_layout = false;
        g_ovshared.lost();
        g_log.write("light: player pointer became invalid; rescanning");
        return;
    }

    float red = 0.0f, blue = 0.0f;
    if (!heal::read_float(GetCurrentProcess(), player + g_layout.red, red) ||
        !heal::read_float(GetCurrentProcess(), player + g_layout.blue, blue)) {
        g_log.write("light: could not read health/focus");
        return;
    }

    if (g_ovshared.light_active.load()) {
        g_ovshared.light_active.store(false);
        g_light_sticky = false;
        g_ovshared.last_light_cast.store(now);
        g_log.write("light: extinguished");
        return;
    }

    if (red <= g_config.dead_threshold) {
        g_log.write("light: refused: dead");
        return;
    }

    float cost = g_config.light_focus_cost;
    if (blue + 0.000001f < cost) {
        if (!g_config.partial_cast || blue <= 0.000001f) {
            g_log.write("light: refused: focus");
            return;
        }
        cost = blue;
    }

    if (g_config.probe_only) {
        char line[192]{};
        std::snprintf(line, sizeof(line), "light: probe mode=screen cost=%.5f blue=%.5f", cost, blue);
        g_log.write(line);
        return;
    }

    const float new_blue = std::max(0.0f, blue - cost);
    if (!heal::write_float(GetCurrentProcess(), player + g_layout.blue, new_blue)) {
        g_log.write("light: failed to write focus");
        return;
    }

    g_ovshared.last_light_cast.store(now);
    g_ovshared.light_active.store(true);
    g_light_sticky = true;
    char line[192]{};
    std::snprintf(line, sizeof(line), "light: cast mode=screen cost=%.5f blue=%.5f", cost, new_blue);
    g_log.write(line);
}

void light_action(uintptr_t base) {
    if (!g_have_layout) return;
    if (g_light_mode == heal::light::Mode::Screen) cast_light(base);
}

DWORD WINAPI probe_thread(LPVOID param) {
    const uintptr_t base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    heal::light::run_probe(GetCurrentProcess(), base, reinterpret_cast<uintptr_t>(param), g_log);
    g_probe_running.store(false);
    return 0;
}

void trigger_probe(uintptr_t base) {
    if (g_probe_running.exchange(true)) return;
    const uintptr_t player = read_player(base);
    const HANDLE thread = CreateThread(nullptr, 0, probe_thread, reinterpret_cast<LPVOID>(player), 0, nullptr);
    if (thread) {
        CloseHandle(thread);
    } else {
        g_probe_running.store(false);
        g_log.write("light: probe thread create failed");
    }
}

DWORD WINAPI worker_thread(LPVOID) {
    g_log.open(heal::appdata_dir() / L"heal_spell.log");
    g_log.write("heal_spell loaded");
    g_config = heal::load_config(heal::module_dir(g_self) / L"config.json", g_log);
    g_hotkey = heal::vk_from_name(g_config.hotkey, VK_F8);
    heal::overlay::start(&g_config, &g_ovshared, &g_log);
    g_light_mode = heal::light::mode_from_string(g_config.light_mode);
    g_light_hotkey = heal::vk_from_name(g_config.light_hotkey, VK_F9);
    g_probe_hotkey = heal::vk_from_name(g_config.light_probe_hotkey, VK_F10);
    g_ovshared.light_mode.store(static_cast<int>(g_light_mode));
    if (g_light_mode == heal::light::Mode::Screen && !g_config.overlay) {
        g_log.write("light: screen mode needs overlay enabled");
    }
    {
        char line[256]{};
        std::snprintf(line, sizeof(line), "config hotkey=%s heal=%.4f focus=%.4f cooldown=%d probe=%d overlay=%d partial=%d light=%s light_hotkey=%s light_focus=%.4f light_glow=%.2f light_auto=%d light_probe_hotkey=%s",
                      g_config.hotkey.c_str(), g_config.heal_amount, g_config.focus_cost,
                      g_config.cooldown_ms, g_config.probe_only ? 1 : 0, g_config.overlay ? 1 : 0,
                      g_config.partial_cast ? 1 : 0, g_config.light_mode.c_str(), g_config.light_hotkey.c_str(),
                      g_config.light_focus_cost, g_config.light_glow, g_config.light_auto ? 1 : 0,
                      g_config.light_probe_hotkey.c_str());
        g_log.write(line);
    }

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
        if (g_ovshared.light_pending.exchange(false)) light_action(base);
        if (game_is_foreground()) {
            const bool probe_down = (GetAsyncKeyState(g_probe_hotkey) & 0x8000) != 0;
            if (probe_down && !g_probe_key_down && g_have_layout) trigger_probe(base);
            g_probe_key_down = probe_down;
        } else {
            g_probe_key_down = false;
        }
        if (!g_have_layout) {
            if (g_last_scan_log == 0 || now - g_last_scan_log > 5000) {
                std::string reason;
                heal::PlayerScan scan = heal::scan_player(GetCurrentProcess(), base, reason);
                if (scan.ok) {
                    g_player_slot = scan.slot - base;
                    g_layout = scan.layout;
                    g_have_layout = true;
                    g_ovshared.locate(scan.slot, scan.layout);
                    if (g_light_mode == heal::light::Mode::Screen && g_light_sticky && g_config.light_auto &&
                        !g_ovshared.light_active.exchange(true)) {
                        g_log.write("light: re-lit after relocation");
                    }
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

            bool light_down = (GetAsyncKeyState(g_light_hotkey) & 0x8000) != 0;
            if (light_down && !g_light_key_down) {
                light_action(base);
            }
            g_light_key_down = light_down;
        } else {
            g_key_down = false;
            g_light_key_down = false;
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

extern "C" __declspec(dllexport) void light_now() {
    const uintptr_t base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    if (g_have_layout) light_action(base);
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
