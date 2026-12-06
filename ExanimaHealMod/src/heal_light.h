#pragma once
#include "heal_common.h"

namespace heal::light {

enum class Mode { Off, Screen };

inline Mode mode_from_string(std::string name) {
    for (char& c : name) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (name == "screen") return Mode::Screen;
    return Mode::Off;
}

} // namespace heal::light
