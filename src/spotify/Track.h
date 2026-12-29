#pragma once
#include <QString>
#include <QUrl>

namespace wavelab {

    class Track
    {
    public:
        Track() = default;
        // Vereiste 22: 22.at least 2 parameterized constructors
        // Deze constructor maakt een track meteen volledig aan, zodat er geen half ingevuld nummer
        // bestaat en er geen setters nodig zijn. Andere: SpectrumAnalyzer(fftSize, bandCount) en
        // Color(r, g, b).
        Track(QString title, QString artist, QString album, QUrl coverUrl, QUrl spotifyUrl,
              int durationMs);

        const QString &title() const;
        const QString &artist() const;
        const QString &album() const;
        const QUrl &coverUrl() const;
        const QUrl &spotifyUrl() const;  // opent het nummer in Spotify
        int durationMs() const;
        bool isValid() const;

    private:
        QString m_title;
        QString m_artist;
        QString m_album;
        QUrl m_coverUrl;
        QUrl m_spotifyUrl;
        int m_durationMs = 0;
    };

}