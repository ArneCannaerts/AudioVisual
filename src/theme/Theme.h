#pragma once
#include <string>
#include <vector>
#include "effects/Color.h"

namespace wavelab {

    // Kleurenschema van de hele app: het venster en de effecten gebruiken dezelfde vier kleuren.
    struct Theme
    {
        std::string name;
        Color background;
        Color base;  // onderkant van een balk of spaak
        Color low;   // top bij een stille band, ook de accentkleur van het venster
        Color high;  // top bij een luide band

        // Ingebouwde thema's; het eerste is de standaard
        static const std::vector<Theme> &presets();

        // Eén regel tekst voor het instellingenbestand: "#rrggbb,#rrggbb,#rrggbb,#rrggbb,naam".
        // De naam staat achteraan, zodat er ook komma's in mogen.
        std::string toString() const;
        static Theme fromString(const std::string &text);  // std::invalid_argument als het niet klopt

        bool operator==(const Theme &other) const;
        bool operator!=(const Theme &other) const { return !(*this == other); }
    };

}
