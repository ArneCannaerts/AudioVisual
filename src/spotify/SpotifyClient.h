#pragma once
#include <QImage>
#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QUrl>
#include "spotify/PlaybackState.h"

class QNetworkReply;
class QNetworkRequest;
class QOAuth2AuthorizationCodeFlow;

namespace wavelab {

    // Adressen van Spotify. Apart, zodat de unit test een nagemaakte server kan gebruiken.
    struct SpotifyEndpoints
    {
        QUrl authorize{"https://accounts.spotify.com/authorize"};
        QUrl token{"https://accounts.spotify.com/api/token"};
        QString player{"https://api.spotify.com/v1/me/player"};
    };

    // Meldt de gebruiker aan bij Spotify en volgt en bedient daarna wat er speelt.
    // Aanmelden gebeurt in de browser (OAuth 2.0 met PKCE): WaveLab ziet het wachtwoord nooit en
    // heeft geen client secret nodig. De tokens blijven in het geheugen en worden niet opgeslagen.
    class SpotifyClient : public QObject
    {
        Q_OBJECT
    public:
        explicit SpotifyClient(QObject *parent = nullptr);
        explicit SpotifyClient(const SpotifyEndpoints &endpoints, QObject *parent = nullptr);

        void login(const QString &clientId);
        void logout();
        bool isLoggedIn() const;

        // Bedienen het actieve Spotify-apparaat (pc, gsm, ...). Vereist Spotify Premium.
        void play();
        void pause();
        void next();
        void previous();

    signals:
        void browserRequested(const QUrl &url);  // open deze pagina om aan te melden
        void loggedIn();
        void loggedOut();
        void playbackChanged(const wavelab::PlaybackState &state);
        void coverChanged(const QImage &cover);  // lege afbeelding als er geen cover is
        void errorOccurred(const QString &message);

    private:
        void onGranted();
        void onTokenRequestFailed();
        void poll();
        void onPlaybackReply(QNetworkReply *reply);
        void sendCommand(const QByteArray &verb, const QString &path);
        void onCommandReply(QNetworkReply *reply);
        QNetworkRequest playerRequest(const QString &path) const;
        void publish(const PlaybackState &state);
        void loadCover(const QUrl &url);
        void fail(const QString &message);

        SpotifyEndpoints m_endpoints;
        QNetworkAccessManager m_network;
        QOAuth2AuthorizationCodeFlow *m_flow = nullptr;  // bestaat enkel tijdens een sessie
        QTimer m_pollTimer;
        QPointer<QNetworkReply> m_playbackReply;
        QPointer<QNetworkReply> m_commandReply;
        QPointer<QNetworkReply> m_coverReply;
        QUrl m_coverUrl;
        bool m_loggedIn = false;
        bool m_waitingForToken = false;  // een 401 gekregen, het token wordt vernieuwd
        bool m_refreshSoon = false;      // een opdracht gelukt terwijl er al een aanvraag liep
        int m_tokenFailures = 0;
    };

}
