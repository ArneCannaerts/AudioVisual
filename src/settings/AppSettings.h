#pragma once
#include <filesystem>
#include <string>
#include <vector>
#include "theme/Theme.h"

namespace wavelab {

    // Instellingen die bewaard blijven tussen twee sessies: het gekozen effect, het thema, de
    // eigen thema's, de venstergrootte en de Client ID voor Spotify (die is niet geheim, tokens worden nooit bewaard).
    // Het bestand bestaat uit regels van de vorm sleutel=waarde.
    class AppSettings
    {
    public:
        AppSettings() = default;
        AppSettings(const AppSettings &other) = default;  // zie vereiste 23 in Color.h
        AppSettings &operator=(const AppSettings &other) = default;

        const std::string &effectName() const;
        void setEffectName(const std::string &name);

        int windowWidth() const;
        int windowHeight() const;
        void setWindowSize(int width, int height);  // std::invalid_argument buiten het bereik

        const std::string &spotifyClientId() const;  // leeg als er nog geen ingesteld is
        void setSpotifyClientId(const std::string &clientId);

        const std::string &themeName() const;
        void setThemeName(const std::string &name);

        const std::vector<Theme> &customThemes() const;
        void setCustomThemes(const std::vector<Theme> &themes);

        bool followCover() const;  // kleuren overnemen van de cover op Spotify
        void setFollowCover(bool follow);

        // Bestaat het bestand niet (eerste start), dan krijg je de standaardwaarden.
        // Gooit std::runtime_error als het bestand onleesbaar of beschadigd is.
        static AppSettings load(const std::filesystem::path &file);

        // Maakt de map aan indien nodig. Gooit std::runtime_error als schrijven mislukt.
        void save(const std::filesystem::path &file) const;

    private:
        std::string m_effectName = "Bars";
        std::string m_spotifyClientId;
        std::string m_themeName = Theme::presets().front().name;
        std::vector<Theme> m_customThemes;
        bool m_followCover = false;
        int m_windowWidth = 1000;
        int m_windowHeight = 600;
    };

}
