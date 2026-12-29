#include "settings/AppSettings.h"

#include <algorithm>
#include <fstream>
#include <stdexcept>
#include <system_error>

namespace wavelab {

    namespace {
        constexpr int kMinSize = 200;
        constexpr int kMaxSize = 10000;

        // Strenger dan std::stoi: "600abc" is ook fout
        int parseInt(const std::string &text)
        {
            std::size_t used = 0;
            const int value = std::stoi(text, &used);
            if (used != text.size())
                throw std::invalid_argument("geen geheel getal: " + text);
            return value;
        }
    }

    const std::string &AppSettings::effectName() const
    {
        return m_effectName;
    }

    void AppSettings::setEffectName(const std::string &name)
    {
        m_effectName = name;
    }

    const std::string &AppSettings::spotifyClientId() const
    {
        return m_spotifyClientId;
    }

    void AppSettings::setSpotifyClientId(const std::string &clientId)
    {
        m_spotifyClientId = clientId;
    }

    const std::string &AppSettings::themeName() const
    {
        return m_themeName;
    }

    void AppSettings::setThemeName(const std::string &name)
    {
        m_themeName = name;
    }

    const std::vector<Theme> &AppSettings::customThemes() const
    {
        return m_customThemes;
    }

    void AppSettings::setCustomThemes(const std::vector<Theme> &themes)
    {
        m_customThemes = themes;
    }

    bool AppSettings::followCover() const
    {
        return m_followCover;
    }

    void AppSettings::setFollowCover(bool follow)
    {
        m_followCover = follow;
    }

    int AppSettings::windowWidth() const
    {
        return m_windowWidth;
    }

    int AppSettings::windowHeight() const
    {
        return m_windowHeight;
    }

    void AppSettings::setWindowSize(int width, int height)
    {
        m_windowWidth = std::clamp(width, kMinSize, kMaxSize);
        m_windowHeight = std::clamp(height, kMinSize, kMaxSize);
    }

    // Vereiste 47: 47.useful usage of (modern) file-I/O
    // load() en save() bewaren o.a. het gekozen effect, het thema en de venstergrootte in een
    // tekstbestand, zodat WaveLab opent zoals je het afsloot. std::ifstream/std::ofstream sluiten het
    // bestand zelf in hun destructor, ook als er halverwege een exception komt. std::filesystem
    // controleert of het bestand bestaat en maakt de map aan bij de eerste keer opslaan.
    AppSettings AppSettings::load(const std::filesystem::path &file, std::vector<std::string> *problems)
    {
        AppSettings settings;
        if (!std::filesystem::exists(file))
            return settings;

        std::ifstream in(file);
        if (!in)
            throw std::runtime_error("Instellingen konden niet geopend worden");

        std::string line;
        while (std::getline(in, line)) {
            if (line.empty())
                continue;
            // Per regel opvangen: één foute regel mag de andere instellingen niet wissen (ticket #6).
            // std::logic_error omvat std::invalid_argument en std::out_of_range (std::stoi).
            try {
                settings.applyLine(line);
            } catch (const std::logic_error &error) {
                if (problems)
                    problems->push_back("Regel overgeslagen: " + line + " (" + error.what() + ")");
            }
        }
        if (in.bad())  // leesfout halverwege: dan ontbreekt er een deel
            throw std::runtime_error("Instellingen konden niet volledig gelezen worden");
        return settings;
    }

    void AppSettings::applyLine(const std::string &line)
    {
        const std::size_t separator = line.find('=');
        if (separator == std::string::npos)
            throw std::invalid_argument("geen '='");

        const std::string key = line.substr(0, separator);
        const std::string value = line.substr(separator + 1);
        if (key == "effect")
            setEffectName(value);
        else if (key == "spotifyClientId")
            setSpotifyClientId(value);
        else if (key == "theme")
            setThemeName(value);
        else if (key == "customTheme")  // één regel per eigen thema
            m_customThemes.push_back(Theme::fromString(value));
        else if (key == "followCover")
            setFollowCover(parseInt(value) != 0);
        else if (key == "width")
            setWindowSize(parseInt(value), m_windowHeight);
        else if (key == "height")
            setWindowSize(m_windowWidth, parseInt(value));
        // Onbekende sleutels negeren: zo blijft een bestand van een nieuwere versie leesbaar
    }

    void AppSettings::save(const std::filesystem::path &file) const
    {
        std::error_code error;  // mislukt dit, dan mislukt het openen hieronder ook
        std::filesystem::create_directories(file.parent_path(), error);

        // Eerst alles naar een tijdelijk bestand, dan pas het echte vervangen. Crasht WaveLab tijdens
        // het schrijven, dan is het vorige bestand nog volledig (ticket #6).
        std::filesystem::path temporary = file;
        temporary += ".tmp";

        std::ofstream out(temporary, std::ios::trunc);
        out << "effect=" << m_effectName << '\n'
            << "width=" << m_windowWidth << '\n'
            << "height=" << m_windowHeight << '\n'
            << "spotifyClientId=" << m_spotifyClientId << '\n'
            << "theme=" << m_themeName << '\n'
            << "followCover=" << (m_followCover ? 1 : 0) << '\n';
        for (const Theme &theme : m_customThemes)
            out << "customTheme=" << theme.toString() << '\n';
        out.close();  // Windows kan een bestand dat nog open is niet hernoemen
        if (!out)
            throw std::runtime_error("Instellingen konden niet opgeslagen worden");

        std::filesystem::rename(temporary, file, error);  // vervangt het oude bestand in één stap
        if (error)
            throw std::runtime_error("Instellingen konden niet vervangen worden: " + error.message());
    }

}
