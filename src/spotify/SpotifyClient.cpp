#include "spotify/SpotifyClient.h"

#include <QHostAddress>
#include <QJsonDocument>
#include <QJsonValue>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QOAuth2AuthorizationCodeFlow>
#include <QOAuthHttpServerReplyHandler>
#include <algorithm>
#include <chrono>
#include <exception>
#include <utility>

namespace wavelab {

    namespace {
        using namespace std::chrono_literals;
        constexpr auto kPollInterval = 5s;    // vaker vragen kost onnodig quotum bij Spotify
        constexpr auto kRetryInterval = 10s;  // na een netwerkfout
        constexpr auto kAfterCommand = 400ms; // Spotify heeft even nodig om een opdracht te verwerken
        constexpr auto kTimeout = 10s;
        constexpr int kMaxTokenFailures = 3;
    }

    SpotifyClient::SpotifyClient(QObject *parent) : SpotifyClient(SpotifyEndpoints{}, parent)
    {
    }

    SpotifyClient::SpotifyClient(const SpotifyEndpoints &endpoints, QObject *parent)
        : QObject(parent), m_endpoints(endpoints)
    {
        m_network.setTransferTimeout(kTimeout);
        m_pollTimer.setSingleShot(true);
        connect(&m_pollTimer, &QTimer::timeout, this, &SpotifyClient::poll);
    }

    bool SpotifyClient::isLoggedIn() const
    {
        return m_loggedIn;
    }

    void SpotifyClient::login(const QString &clientId)
    {
        logout();  // ook een vorige poging die in de browser is blijven hangen

        m_flow = new QOAuth2AuthorizationCodeFlow(&m_network, this);
        m_flow->setAuthorizationUrl(m_endpoints.authorize);
        m_flow->setTokenUrl(m_endpoints.token);
        m_flow->setClientIdentifier(clientId);
        m_flow->setPkceMethod(QOAuth2AuthorizationCodeFlow::PkceMethod::S256);
        m_flow->setRequestedScopeTokens({"user-read-currently-playing", "user-modify-playback-state"});
        m_flow->setAutoRefresh(true);  // een token is maar een uur geldig

        // Kleine lokale webserver die de browser na het aanmelden terugkrijgt. Enkel bereikbaar vanaf
        // deze pc. De poort is vrij te kiezen, Spotify vergelijkt bij PKCE enkel de rest van het adres.
        auto *handler = new QOAuthHttpServerReplyHandler(QHostAddress::LocalHost, 0, m_flow);
        handler->setCallbackHost("127.0.0.1");  // Spotify weigert "localhost"
        handler->setCallbackPath("/callback");
        handler->setCallbackText("WaveLab is klaar. Je mag dit tabblad sluiten.");
        m_flow->setReplyHandler(handler);
        if (!handler->isListening()) {
            fail("Aanmelden bij Spotify kon niet gestart worden.");
            return;
        }

        connect(m_flow, &QAbstractOAuth::authorizeWithBrowser, this, &SpotifyClient::browserRequested);
        connect(m_flow, &QAbstractOAuth::granted, this, &SpotifyClient::onGranted);
        connect(m_flow, &QAbstractOAuth::requestFailed, this, &SpotifyClient::onTokenRequestFailed);
        connect(m_flow, &QAbstractOAuth2::serverReportedErrorOccurred, this,
                [this](const QString &error) {
                    fail(error == "access_denied"
                             ? QString("Je hebt WaveLab geen toegang gegeven tot Spotify.")
                             : QString("Spotify weigerde de aanmelding: %1").arg(error));
                });
        m_flow->grant();
    }

    void SpotifyClient::logout()
    {
        const bool wasActive = m_flow != nullptr;
        m_loggedIn = false;
        m_waitingForToken = false;
        m_refreshSoon = false;
        m_tokenFailures = 0;
        m_pollTimer.stop();
        m_coverUrl.clear();
        if (m_playbackReply)
            m_playbackReply->abort();
        if (m_commandReply)
            m_commandReply->abort();
        if (m_coverReply)
            m_coverReply->abort();
        if (m_flow) {
            m_flow->disconnect(this);
            m_flow->deleteLater();  // kan opgeroepen zijn vanuit een signaal van m_flow zelf
            m_flow = nullptr;
        }
        if (wasActive)
            emit loggedOut();
    }

    void SpotifyClient::fail(const QString &message)
    {
        logout();
        emit errorOccurred(message);
    }

    // Komt na het aanmelden en ook telkens als het token vernieuwd is
    void SpotifyClient::onGranted()
    {
        m_tokenFailures = 0;
        if (!m_loggedIn) {
            m_loggedIn = true;
            emit loggedIn();
            poll();
        } else if (m_waitingForToken) {
            poll();
        }
    }

    void SpotifyClient::onTokenRequestFailed()
    {
        ++m_tokenFailures;
        if (!m_loggedIn || m_tokenFailures >= kMaxTokenFailures) {
            fail("Aanmelden bij Spotify is mislukt. Controleer je Client ID en probeer opnieuw.");
            return;
        }
        m_waitingForToken = false;
        m_pollTimer.start(kRetryInterval);
    }

    void SpotifyClient::play() { sendCommand("PUT", "/play"); }
    void SpotifyClient::pause() { sendCommand("PUT", "/pause"); }
    void SpotifyClient::next() { sendCommand("POST", "/next"); }
    void SpotifyClient::previous() { sendCommand("POST", "/previous"); }

    QNetworkRequest SpotifyClient::playerRequest(const QString &path) const
    {
        QNetworkRequest request(QUrl(m_endpoints.player + path));
        request.setRawHeader("Authorization", "Bearer " + m_flow->token().toUtf8());
        return request;
    }

    void SpotifyClient::sendCommand(const QByteArray &verb, const QString &path)
    {
        // Eén opdracht tegelijk: Spotify garandeert de volgorde niet als ze door elkaar lopen
        if (!m_loggedIn || m_commandReply)
            return;

        QNetworkReply *reply = m_network.sendCustomRequest(playerRequest(path), verb, QByteArray());
        m_commandReply = reply;
        connect(reply, &QNetworkReply::finished, this, [this, reply] {
            reply->deleteLater();
            m_commandReply.clear();
            if (m_loggedIn)
                onCommandReply(reply);
        });
    }

    void SpotifyClient::onCommandReply(QNetworkReply *reply)
    {
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status >= 200 && status < 300) {
            // Snel het nieuwe nummer tonen, maar een wachttijd die Spotify oplegde niet inkorten
            if (m_playbackReply)
                m_refreshSoon = true;
            else if (m_pollTimer.remainingTimeAsDuration() <= kRetryInterval)
                m_pollTimer.start(kAfterCommand);
            return;
        }

        const QString reason =
            QJsonDocument::fromJson(reply->readAll())["error"]["reason"].toString();
        if (status == 401) {
            emit errorOccurred("De verbinding met Spotify wordt vernieuwd. Probeer het zo opnieuw.");
            if (!m_waitingForToken)
                poll();  // vernieuwt het token als dat verlopen is
        } else if (reason == "PREMIUM_REQUIRED") {
            emit errorOccurred("Spotify bedienen kan enkel met Spotify Premium.");
        } else if (status == 403) {
            emit errorOccurred("Dat kan nu niet, bijvoorbeeld omdat er geen vorig nummer is.");
        } else if (status == 404) {
            emit errorOccurred("Geen actief apparaat. Start eerst een nummer in Spotify zelf.");
        } else if (status == 429) {
            emit errorOccurred("Te veel opdrachten na elkaar. Wacht even en probeer opnieuw.");
        } else {
            emit errorOccurred("Spotify heeft de opdracht niet uitgevoerd. Probeer opnieuw.");
        }
    }

    void SpotifyClient::poll()
    {
        if (!m_loggedIn || m_playbackReply)
            return;

        QNetworkReply *reply =
            m_network.get(playerRequest("/currently-playing?additional_types=track,episode"));
        m_playbackReply = reply;
        connect(reply, &QNetworkReply::finished, this, [this, reply] {
            reply->deleteLater();
            m_playbackReply.clear();
            if (m_loggedIn)  // false als logout() de aanvraag afbrak
                onPlaybackReply(reply);
        });
    }

    void SpotifyClient::onPlaybackReply(QNetworkReply *reply)
    {
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const bool retried = std::exchange(m_waitingForToken, false);
        const bool refreshSoon = std::exchange(m_refreshSoon, false);

        switch (status) {
        case 200:
            try {
                publish(PlaybackState::fromJson(reply->readAll()));
            } catch (const std::exception &error) {
                emit errorOccurred(QString::fromUtf8(error.what()));
            }
            m_pollTimer.start(refreshSoon ? kAfterCommand : kPollInterval);
            break;
        case 204:  // er speelt niets
            publish(PlaybackState{});
            m_pollTimer.start(refreshSoon ? kAfterCommand : kPollInterval);
            break;
        case 401:  // token verlopen: één keer vernieuwen en opnieuw proberen
            if (retried) {
                fail("Je Spotify-sessie is verlopen. Verbind opnieuw.");
            } else {
                m_waitingForToken = true;
                m_flow->refreshTokens();
            }
            break;
        case 403:
            fail("Spotify weigert de toegang. De eigenaar van de Client ID heeft Premium nodig en "
                 "je account moet bij User Management staan.");
            break;
        case 429: {  // te veel aanvragen: Spotify zegt zelf hoe lang we moeten wachten
            const int seconds = std::clamp(reply->rawHeader("Retry-After").toInt(), 5, 24 * 3600);
            emit errorOccurred(QString("Spotify is tijdelijk niet beschikbaar, nieuwe poging over %1 s.")
                                   .arg(seconds));
            m_pollTimer.start(std::chrono::seconds(seconds));
            break;
        }
        default:
            emit errorOccurred("Spotify is niet bereikbaar, WaveLab probeert het zo opnieuw.");
            m_pollTimer.start(kRetryInterval);
        }
    }

    void SpotifyClient::publish(const PlaybackState &state)
    {
        emit playbackChanged(state);
        if (state.track.coverUrl() != m_coverUrl)
            loadCover(state.track.coverUrl());
    }

    void SpotifyClient::loadCover(const QUrl &url)
    {
        m_coverUrl = url;
        if (m_coverReply)
            m_coverReply->abort();
        emit coverChanged(QImage());  // nooit de cover van het vorige nummer laten staan
        if (url.isEmpty())
            return;

        QNetworkReply *reply = m_network.get(QNetworkRequest(url));
        m_coverReply = reply;
        connect(reply, &QNetworkReply::finished, this, [this, reply] {
            reply->deleteLater();
            if (reply->error() == QNetworkReply::NoError)
                emit coverChanged(QImage::fromData(reply->readAll()));
        });
    }

}
