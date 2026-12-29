#pragma once
#include <filesystem>
#include <string>
#include <vector>
#include "theme/Theme.h"

namespace wavelab {

    // Instellingen die bewaard blijven tussen twee sessies: het gekozen effect, het thema, de
    // eigen thema's, de venstergrootte en de Client ID voor Spotify (die is niet geheim, tokens worden
    // nooit bewaard).
    // Het bestand bestaat uit regels van de vorm sleutel=waarde.
    class AppSettings
    {
    public:
        // Vereiste 21: 21.at least 2 default constructors
        // AppSettings() geeft de standaardinstellingen (Bars, 1000x600) voor de eerste start of als
        // het bestand niet leesbaar is; de waarden staan bij de members onderaan. De tweede is Track()
        // in Track.h: een lege track betekent dat er niets speelt. EffectFactory() is een derde, die
        // de effecten registreert.
        AppSettings() = default;
        AppSettings(const AppSettings &other) = default;  // zie vereiste 23 in Color.h
        AppSettings &operator=(const AppSettings &other) = default;

        const std::string &effectName() const;
        void setEffectName(const std::string &name);

        // Vereiste 32: 32.useful getters and setters for member variables
        // setWindowSize() bewaakt de grenzen: een waarde buiten 200..10000 wordt begrensd. Met publieke
        // members kon een beschadigd bestand een onbruikbaar venster geven. De getters zijn const:
        // lezen verandert de instellingen niet.
        int windowWidth() const;
        int windowHeight() const;
        void setWindowSize(int width, int height);

        const std::string &spotifyClientId() const;  // leeg als er nog geen ingesteld is
        void setSpotifyClientId(const std::string &clientId);

        const std::string &themeName() const;
        void setThemeName(const std::string &name);

        const std::vector<Theme> &customThemes() const;
        void setCustomThemes(const std::vector<Theme> &themes);

        bool followCover() const;  // kleuren overnemen van de cover op Spotify
        void setFollowCover(bool follow);

        // Bestaat het bestand niet (eerste start), dan krijg je de standaardwaarden.
        // Een foute regel wordt overgeslagen en in 'problems' gemeld, de rest van het bestand telt wel.
        // Gooit std::runtime_error als het bestand niet gelezen kan worden.
        static AppSettings load(const std::filesystem::path &file,
                                std::vector<std::string> *problems = nullptr);

        // Maakt de map aan indien nodig. Gooit std::runtime_error als schrijven mislukt; het vorige
        // bestand blijft dan ongewijzigd.
        void save(const std::filesystem::path &file) const;

    private:
        void applyLine(const std::string &line);  // std::logic_error als de regel niet klopt

        std::string m_effectName = "Bars";
        std::string m_spotifyClientId;
        std::string m_themeName = Theme::presets().front().name;
        std::vector<Theme> m_customThemes;
        bool m_followCover = false;
        int m_windowWidth = 1000;
        int m_windowHeight = 600;
    };

}
