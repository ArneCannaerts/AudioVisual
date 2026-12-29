#include "theme/Theme.h"

#include <cstdint>
#include <cstdio>
#include <stdexcept>

namespace wavelab {

    namespace {
        constexpr std::size_t kColorLength = 7;  // "#rrggbb"
        constexpr std::size_t kNamePosition = 4 * (kColorLength + 1);

        std::string toHex(const Color &color)
        {
            char text[kColorLength + 1];
            std::snprintf(text, sizeof(text), "#%02x%02x%02x", color.red(), color.green(), color.blue());
            return text;
        }

        Color parseColor(const std::string &text)
        {
            if (text.size() != kColorLength || text[0] != '#'
                || text.find_first_not_of("0123456789abcdefABCDEF", 1) != std::string::npos)
                throw std::invalid_argument("geen kleur: " + text);
            return Color(static_cast<std::uint32_t>(std::stoul(text.substr(1), nullptr, 16)));
        }
    }

    const std::vector<Theme> &Theme::presets()
    {
        static const std::vector<Theme> themes{
            {"Oceaan", Color(0x0D0D1A), Color(0x1A338C), Color(0x1ABFD9), Color(0xF24099)},
            {"Zonsondergang", Color(0x1C0F1A), Color(0x7A1F4B), Color(0xFF7A3D), Color(0xFFD447)},
            {"Bos", Color(0x0C1510), Color(0x1D5C3A), Color(0x4CC27A), Color(0xD9F26B)},
            {"Neon", Color(0x0A0612), Color(0x4B1D9E), Color(0xB04DFF), Color(0x39FFB6)},
            {"Grijs", Color(0x141414), Color(0x4A4A4A), Color(0xB0B0B0), Color(0xFFFFFF)},
            {"Licht", Color(0xF4F5F9), Color(0x9DB4E8), Color(0x2F6FE4), Color(0xE0367F)},
        };
        return themes;
    }

    std::string Theme::toString() const
    {
        return toHex(background) + ',' + toHex(base) + ',' + toHex(low) + ',' + toHex(high) + ',' + name;
    }

    // Vereiste 44: 44.useful string class usage (c++ functionality)
    // Een thema wordt als één std::string bewaard. fromString() knipt die met substr() in stukken en
    // parseColor() controleert elke kleur met find_first_not_of() en std::stoul(). std::string regelt
    // zelf het geheugen en kent zijn lengte, dus een te korte regel geeft een nette fout en geen
    // crash.
    Theme Theme::fromString(const std::string &text)
    {
        if (text.size() <= kNamePosition)
            throw std::invalid_argument("onvolledig thema: " + text);
        const auto color = [&text](std::size_t index) {
            const std::size_t start = index * (kColorLength + 1);
            if (text[start + kColorLength] != ',')
                throw std::invalid_argument("ongeldig thema: " + text);
            return parseColor(text.substr(start, kColorLength));
        };
        return {text.substr(kNamePosition), color(0), color(1), color(2), color(3)};
    }

    bool Theme::operator==(const Theme &other) const
    {
        return name == other.name && background == other.background && base == other.base
            && low == other.low && high == other.high;
    }

}
