#pragma once
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <mutex>
#include <string>
#include <vector>

namespace heal {

inline std::string timestamp() {
    SYSTEMTIME st{};
    GetLocalTime(&st);
    char buf[64]{};
    std::snprintf(buf, sizeof(buf), "%04u-%02u-%02u %02u:%02u:%02u.%03u",
                  st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    return buf;
}

inline std::filesystem::path appdata_dir() {
    wchar_t buf[MAX_PATH]{};
    DWORD n = GetEnvironmentVariableW(L"APPDATA", buf, MAX_PATH);
    std::filesystem::path p = (n > 0 && n < MAX_PATH) ? std::filesystem::path(buf) : std::filesystem::temp_directory_path();
    p /= L"ExanimaHealMod";
    std::error_code ec;
    std::filesystem::create_directories(p, ec);
    return p;
}

inline std::filesystem::path module_dir(HMODULE mod) {
    wchar_t buf[MAX_PATH]{};
    DWORD n = GetModuleFileNameW(mod, buf, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return std::filesystem::current_path();
    return std::filesystem::path(buf).parent_path();
}

inline std::string to_utf8(const std::wstring& text) {
    if (text.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
    if (n <= 0) return {};
    std::string out(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), n, nullptr, nullptr);
    return out;
}

class Log {
public:
    void open(const std::filesystem::path& file) {
        std::lock_guard<std::mutex> lock(mutex_);
        path_ = file;
        std::error_code ec;
        std::filesystem::create_directories(path_.parent_path(), ec);
        file_.open(path_, std::ios::app);
    }

    void write(const std::string& line) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!file_.is_open() && !path_.empty()) {
            file_.open(path_, std::ios::app);
        }
        if (file_.is_open()) {
            file_ << timestamp() << " " << line << "\n";
            file_.flush();
        }
    }

private:
    std::mutex mutex_;
    std::filesystem::path path_;
    std::ofstream file_;
};

struct Config {
    std::string hotkey = "F8";
    float heal_amount = 0.05f;
    float focus_cost = 0.10f;
    float red_max = 0.25f;
    float focus_cap = 1.0f;
    float dead_threshold = 0.005f;
    int cooldown_ms = 1000;
    bool allow_knocked_out = true;
    bool probe_only = false;
    bool overlay = true;
    bool partial_cast = true;
    int overlay_size = 64;
    int overlay_margin_x = 24;
    int overlay_margin_y = 24;
    std::string light_mode = "off";
    std::string light_hotkey = "F9";
    std::string light_probe_hotkey = "F10";
    float light_focus_cost = 0.10f;
    float light_glow = 0.50f;
    bool light_auto = true;
};

inline std::string trim(std::string s) {
    auto not_space = [](unsigned char c) { return !std::isspace(c); };
    s.erase(s.begin(), std::find_if(s.begin(), s.end(), not_space));
    s.erase(std::find_if(s.rbegin(), s.rend(), not_space).base(), s.end());
    return s;
}

inline std::string json_value(const std::string& text, const std::string& key) {
    const std::string needle = "\"" + key + "\"";
    size_t pos = text.find(needle);
    if (pos == std::string::npos) return {};
    pos = text.find(':', pos + needle.size());
    if (pos == std::string::npos) return {};
    size_t start = pos + 1;
    while (start < text.size() && std::isspace(static_cast<unsigned char>(text[start]))) ++start;
    if (start >= text.size()) return {};
    if (text[start] == '"') {
        size_t end = text.find('"', start + 1);
        if (end == std::string::npos) return {};
        return text.substr(start + 1, end - start - 1);
    }
    size_t end = start;
    while (end < text.size() && text[end] != ',' && text[end] != '\n' && text[end] != '\r' && text[end] != '}') ++end;
    return trim(text.substr(start, end - start));
}

inline bool json_bool(const std::string& text, const std::string& key, bool fallback) {
    std::string v = json_value(text, key);
    if (v == "true" || v == "1") return true;
    if (v == "false" || v == "0") return false;
    return fallback;
}

inline float json_float(const std::string& text, const std::string& key, float fallback) {
    std::string v = json_value(text, key);
    if (v.empty()) return fallback;
    char* end = nullptr;
    float f = std::strtof(v.c_str(), &end);
    return (end && end != v.c_str() && std::isfinite(f)) ? f : fallback;
}

inline int json_int(const std::string& text, const std::string& key, int fallback) {
    std::string v = json_value(text, key);
    if (v.empty()) return fallback;
    char* end = nullptr;
    long i = std::strtol(v.c_str(), &end, 10);
    return (end && end != v.c_str()) ? static_cast<int>(i) : fallback;
}

inline int vk_from_name(std::string name, int fallback) {
    for (char& c : name) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    if (name.size() >= 2 && name[0] == 'F') {
        char* end = nullptr;
        long n = std::strtol(name.c_str() + 1, &end, 10);
        if (end && *end == '\0' && n >= 1 && n <= 24) return VK_F1 + static_cast<int>(n) - 1;
    }
    if (name == "INSERT" || name == "INS") return VK_INSERT;
    if (name == "DELETE" || name == "DEL") return VK_DELETE;
    if (name == "HOME") return VK_HOME;
    if (name == "END") return VK_END;
    if (name == "PAGEUP" || name == "PGUP") return VK_PRIOR;
    if (name == "PAGEDOWN" || name == "PGDN") return VK_NEXT;
    if (name.size() == 1) {
        SHORT v = VkKeyScanA(name[0]);
        if (v != -1) return v & 0xFF;
    }
    return fallback;
}

inline Config load_config(const std::filesystem::path& path, Log& log) {
    Config cfg;
    std::ifstream in(path);
    if (!in) {
        log.write("config.json not found; using defaults");
        return cfg;
    }
    std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    cfg.hotkey = json_value(text, "hotkey");
    if (cfg.hotkey.empty()) cfg.hotkey = "F8";
    cfg.heal_amount = json_float(text, "heal_amount", cfg.heal_amount);
    cfg.focus_cost = json_float(text, "focus_cost", cfg.focus_cost);
    cfg.red_max = json_float(text, "red_max", cfg.red_max);
    cfg.focus_cap = json_float(text, "focus_cap", cfg.focus_cap);
    cfg.dead_threshold = json_float(text, "dead_threshold", cfg.dead_threshold);
    cfg.cooldown_ms = json_int(text, "cooldown_ms", cfg.cooldown_ms);
    cfg.allow_knocked_out = json_bool(text, "allow_knocked_out", cfg.allow_knocked_out);
    cfg.probe_only = json_bool(text, "probe_only", cfg.probe_only);
    cfg.overlay = json_bool(text, "overlay", cfg.overlay);
    cfg.partial_cast = json_bool(text, "partial_cast", cfg.partial_cast);
    cfg.overlay_size = json_int(text, "overlay_size", cfg.overlay_size);
    cfg.overlay_margin_x = json_int(text, "overlay_margin_x", cfg.overlay_margin_x);
    cfg.overlay_margin_y = json_int(text, "overlay_margin_y", cfg.overlay_margin_y);
    cfg.light_mode = json_value(text, "light_mode");
    if (cfg.light_mode.empty()) cfg.light_mode = "off";
    cfg.light_hotkey = json_value(text, "light_hotkey");
    if (cfg.light_hotkey.empty()) cfg.light_hotkey = "F9";
    cfg.light_probe_hotkey = json_value(text, "light_probe_hotkey");
    if (cfg.light_probe_hotkey.empty()) cfg.light_probe_hotkey = "F10";
    cfg.light_focus_cost = json_float(text, "light_focus_cost", cfg.light_focus_cost);
    cfg.light_glow = json_float(text, "light_glow", cfg.light_glow);
    cfg.light_auto = json_bool(text, "light_auto", cfg.light_auto);

    cfg.heal_amount = std::clamp(cfg.heal_amount, 0.001f, 0.25f);
    cfg.focus_cost = std::clamp(cfg.focus_cost, 0.0f, 1.0f);
    cfg.red_max = std::clamp(cfg.red_max, 0.01f, 0.25f);
    cfg.focus_cap = std::clamp(cfg.focus_cap, 0.01f, 1.0f);
    cfg.dead_threshold = std::clamp(cfg.dead_threshold, 0.0f, 0.05f);
    cfg.cooldown_ms = std::clamp(cfg.cooldown_ms, 0, 60000);
    cfg.overlay_size = std::clamp(cfg.overlay_size, 24, 192);
    cfg.overlay_margin_x = std::clamp(cfg.overlay_margin_x, 0, 1024);
    cfg.overlay_margin_y = std::clamp(cfg.overlay_margin_y, 0, 1024);
    cfg.light_focus_cost = std::clamp(cfg.light_focus_cost, 0.0f, 1.0f);
    cfg.light_glow = std::clamp(cfg.light_glow, 0.05f, 1.0f);
    return cfg;
}

} // namespace heal
