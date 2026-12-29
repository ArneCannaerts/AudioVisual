#include "spotify/SpotifyClient.h"

#include <QBuffer>
#include <QCryptographicHash>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUrlQuery>
#include <QtTest>
#include <stdexcept>

namespace wavelab {

    // Nagemaakte Spotify-server op deze pc, zodat de test geen account of internet nodig heeft.
    class FakeSpotify : public QTcpServer
    {
        Q_OBJECT
    public:
        FakeSpotify()
        {
            connect(this, &QTcpServer::newConnection, this, [this] {
                QTcpSocket *socket = nextPendingConnection();
                connect(socket, &QTcpSocket::readyRead, this, [this, socket] { read(socket); });
                connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
            });
            listen(QHostAddress::LocalHost);
        }

        SpotifyEndpoints endpoints() const
        {
            return {QUrl(address("/authorize")), QUrl(address("/token")), address("/player")};
        }

        QString address(const QString &path) const
        {
            return QString("http://127.0.0.1:%1%2").arg(serverPort()).arg(path);
        }

        int playbackStatus = 200;
        QByteArray playbackBody;
        QByteArray validToken = "token1";  // elk ander token geeft 401
        int tokenStatus = 200;
        int playbackRequests = 0;
        QList<QUrlQuery> tokenRequests;
        int commandStatus = 204;
        QByteArray commandBody;
        QList<QByteArray> commands;  // bv. "PUT /player/pause"

    private:
        void read(QTcpSocket *socket)
        {
            const QByteArray data = socket->property("data").toByteArray() + socket->readAll();
            socket->setProperty("data", data);
            const qsizetype headerEnd = data.indexOf("\r\n\r\n");
            if (headerEnd < 0)
                return;
            const QByteArray headers = data.left(headerEnd).toLower();
            const qsizetype lengthAt = headers.indexOf("content-length:");
            const qsizetype length =
                lengthAt < 0 ? 0 : headers.mid(lengthAt + 15).split('\r').first().trimmed().toInt();
            const QByteArray body = data.mid(headerEnd + 4);
            if (body.size() < length)
                return;

            const QByteArray path = data.split(' ').at(1).split('?').first();
            if (path == "/token") {
                tokenRequests << QUrlQuery(QString::fromUtf8(body));
                const QByteArray token = "token" + QByteArray::number(tokenRequests.size());
                reply(socket, tokenStatus, "application/json",
                      "{\"access_token\":\"" + token + "\",\"token_type\":\"Bearer\","
                      "\"expires_in\":3600,\"refresh_token\":\"vernieuw\"}");
            } else if (path == "/player/currently-playing") {
                ++playbackRequests;
                const bool valid = headers.contains("authorization: bearer " + validToken);
                reply(socket, valid ? playbackStatus : 401, "application/json",
                      valid ? playbackBody : QByteArray());
            } else if (path.startsWith("/player/")) {
                const bool valid = headers.contains("authorization: bearer " + validToken);
                commands << data.split(' ').first() + ' ' + path;
                reply(socket, valid ? commandStatus : 401, "application/json", commandBody);
            } else {
                QByteArray png;
                QBuffer buffer(&png);
                QImage image(300, 300, QImage::Format_RGB32);
                image.fill(Qt::red);
                image.save(&buffer, "PNG");
                reply(socket, 200, "image/png", png);
            }
        }

        static void reply(QTcpSocket *socket, int status, const QByteArray &type, const QByteArray &body)
        {
            socket->write("HTTP/1.1 " + QByteArray::number(status) + " X\r\nContent-Type: " + type
                          + "\r\nRetry-After: 7\r\nConnection: close\r\nContent-Length: "
                          + QByteArray::number(body.size()) + "\r\n\r\n" + body);
            socket->disconnectFromHost();
        }
    };

    class SpotifyClientTest : public QObject
    {
        Q_OBJECT
    private slots:
        void initTestCase();
        void readsTrackFromJson();
        void readsPodcastFromJson();
        void nothingPlayingIsInvalidTrack();
        void brokenJsonThrows();
        void loginShowsTrackAndCover();
        void expiredTokenIsRefreshed();
        void unusableTokenLogsOut();
        void nothingPlayingAfterLogin();
        void deniedLoginGivesError();
        void failedTokenRequestGivesError();
        void refusedAccountLogsOut();
        void tooManyRequestsWaits();
        void logoutStopsPolling();
        void buttonsControlSpotify();
        void newTrackShowsQuicklyAfterSkip();
        void refusedCommandExplainsWhy_data();
        void refusedCommandExplainsWhy();
        void commandsNeedLogin();

    private:
        // Doet wat de browser doet: naar het terugkeeradres van WaveLab gaan
        void answerLogin(const QUrl &loginPage, const QString &answer);
        void login(SpotifyClient &client, const QString &answer = "code=geheim");

        QNetworkAccessManager m_browser;
        QUrlQuery m_loginQuery;
    };

    // Antwoord van Spotify voor een nummer; images is de inhoud van de lijst met covers.
    // Staat onder de klassen, want moc verslikt zich in een raw string daarboven.
    static QByteArray trackJson(const QByteArray &images)
    {
        return QByteArray(R"({"is_playing": true, "progress_ms": 61000, "item": {
            "type": "track", "name": "Titel <1> & meer", "duration_ms": 200000,
            "artists": [{"name": "Eerste"}, {"name": "Tweede"}],
            "external_urls": {"spotify": "https://open.spotify.com/track/abc"},
            "album": {"name": "Album", "images": [%1]}}})").replace("%1", images);
    }

    void SpotifyClientTest::initTestCase()
    {
        qRegisterMetaType<wavelab::PlaybackState>();
    }

    void SpotifyClientTest::answerLogin(const QUrl &loginPage, const QString &answer)
    {
        m_loginQuery = QUrlQuery(loginPage);
        QUrl back(m_loginQuery.queryItemValue("redirect_uri", QUrl::FullyDecoded));
        back.setQuery(answer + "&state=" + m_loginQuery.queryItemValue("state"));
        m_browser.get(QNetworkRequest(back));
    }

    void SpotifyClientTest::login(SpotifyClient &client, const QString &answer)
    {
        connect(&client, &SpotifyClient::browserRequested, this,
                [this, answer](const QUrl &url) { answerLogin(url, answer); });
        client.login("mijn-client-id");
    }

    void SpotifyClientTest::readsTrackFromJson()
    {
        const PlaybackState state = PlaybackState::fromJson(trackJson(
            R"({"url":"http://c/640","width":640},{"url":"http://c/300","width":300},
                     {"url":"http://c/64","width":64})"));
        QVERIFY(state.track.isValid());
        QVERIFY(state.isPlaying);
        QCOMPARE(state.progressMs, 61000);
        QCOMPARE(state.track.title(), QString("Titel <1> & meer"));
        QCOMPARE(state.track.artist(), QString("Eerste, Tweede"));
        QCOMPARE(state.track.album(), QString("Album"));
        QCOMPARE(state.track.durationMs(), 200000);
        QCOMPARE(state.track.spotifyUrl(), QUrl("https://open.spotify.com/track/abc"));
        QCOMPARE(state.track.coverUrl(), QUrl("http://c/300"));  // kleinste die scherp genoeg is
    }

    void SpotifyClientTest::readsPodcastFromJson()
    {
        const PlaybackState state = PlaybackState::fromJson(R"({"is_playing": false, "item": {
            "type": "episode", "name": "Aflevering", "duration_ms": 5, "show": {"name": "Show"},
            "images": [{"url": "http://c/x", "width": null}]}})");
        QCOMPARE(state.track.artist(), QString("Show"));
        QCOMPARE(state.track.coverUrl(), QUrl("http://c/x"));
        QVERIFY(!state.isPlaying);
    }

    void SpotifyClientTest::nothingPlayingIsInvalidTrack()
    {
        QVERIFY(!PlaybackState::fromJson(R"({"is_playing": true, "item": null})").track.isValid());
    }

    void SpotifyClientTest::brokenJsonThrows()
    {
        QVERIFY_THROWS_EXCEPTION(std::runtime_error, PlaybackState::fromJson("<html>"));
    }

    void SpotifyClientTest::loginShowsTrackAndCover()
    {
        FakeSpotify server;
        server.playbackBody = trackJson(
            "{\"url\":\"" + server.address("/cover.png").toUtf8() + "\",\"width\":300}");
        SpotifyClient client(server.endpoints());
        QSignalSpy playback(&client, &SpotifyClient::playbackChanged);
        QSignalSpy cover(&client, &SpotifyClient::coverChanged);
        login(client);

        QTRY_COMPARE(cover.size(), 2);  // eerst leeg, dan de nieuwe
        QVERIFY(client.isLoggedIn());
        QCOMPARE(cover.last().first().value<QImage>().size(), QSize(300, 300));
        QCOMPARE(playback.first().first().value<PlaybackState>().track.album(), QString("Album"));

        // Wat Spotify voorschrijft voor het aanmelden
        QCOMPARE(m_loginQuery.queryItemValue("client_id"), QString("mijn-client-id"));
        QStringList scopes = m_loginQuery.queryItemValue("scope", QUrl::FullyDecoded)
                                 .split(QRegularExpression("[ +]"));
        scopes.sort();
        QCOMPARE(scopes, QStringList({"user-modify-playback-state", "user-read-currently-playing"}));
        QCOMPARE(m_loginQuery.queryItemValue("code_challenge_method"), QString("S256"));
        const QString redirect = m_loginQuery.queryItemValue("redirect_uri", QUrl::FullyDecoded);
        QVERIFY2(QRegularExpression("^http://127\\.0\\.0\\.1:\\d+/callback$").match(redirect).hasMatch(),
                 qPrintable(redirect));
        const QUrlQuery token = server.tokenRequests.first();
        QCOMPARE(token.queryItemValue("redirect_uri", QUrl::FullyDecoded), redirect);
        QCOMPARE(token.queryItemValue("code"), QString("geheim"));
        const QByteArray hash = QCryptographicHash::hash(token.queryItemValue("code_verifier").toUtf8(),
                                                         QCryptographicHash::Sha256);
        QCOMPARE(m_loginQuery.queryItemValue("code_challenge").toUtf8(),
                 hash.toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals));
    }

    void SpotifyClientTest::expiredTokenIsRefreshed()
    {
        FakeSpotify server;
        server.playbackBody = trackJson("");
        server.validToken = "token2";  // het eerste token is meteen verlopen
        SpotifyClient client(server.endpoints());
        QSignalSpy playback(&client, &SpotifyClient::playbackChanged);
        login(client);

        QTRY_COMPARE(playback.size(), 1);
        QVERIFY(client.isLoggedIn());
        QCOMPARE(server.tokenRequests.size(), 2);
        const QUrlQuery refresh = server.tokenRequests.last();
        QCOMPARE(refresh.queryItemValue("grant_type"), QString("refresh_token"));
        QCOMPARE(refresh.queryItemValue("refresh_token"), QString("vernieuw"));
        QCOMPARE(refresh.queryItemValue("client_id"), QString("mijn-client-id"));
    }

    void SpotifyClientTest::unusableTokenLogsOut()
    {
        FakeSpotify server;
        server.validToken = "nooit";
        SpotifyClient client(server.endpoints());
        QSignalSpy errors(&client, &SpotifyClient::errorOccurred);
        login(client);
        QTRY_COMPARE(errors.size(), 1);
        QVERIFY(!client.isLoggedIn());
        QCOMPARE(server.playbackRequests, 2);  // één keer opnieuw geprobeerd, geen eindeloze lus
    }

    void SpotifyClientTest::nothingPlayingAfterLogin()
    {
        FakeSpotify server;
        server.playbackStatus = 204;
        SpotifyClient client(server.endpoints());
        QSignalSpy playback(&client, &SpotifyClient::playbackChanged);
        login(client);
        QTRY_COMPARE(playback.size(), 1);
        QVERIFY(!playback.first().first().value<PlaybackState>().track.isValid());
    }

    void SpotifyClientTest::deniedLoginGivesError()
    {
        FakeSpotify server;
        SpotifyClient client(server.endpoints());
        QSignalSpy errors(&client, &SpotifyClient::errorOccurred);
        QSignalSpy loggedOut(&client, &SpotifyClient::loggedOut);
        login(client, "error=access_denied");
        QTRY_COMPARE(errors.size(), 1);
        QCOMPARE(errors.first().first().toString(),
                 QString("Je hebt WaveLab geen toegang gegeven tot Spotify."));
        QCOMPARE(loggedOut.size(), 1);
        QVERIFY(!client.isLoggedIn());
    }

    void SpotifyClientTest::failedTokenRequestGivesError()
    {
        FakeSpotify server;
        server.tokenStatus = 400;
        SpotifyClient client(server.endpoints());
        QSignalSpy errors(&client, &SpotifyClient::errorOccurred);
        login(client);
        QTRY_COMPARE(errors.size(), 1);
        QVERIFY(!client.isLoggedIn());
    }

    void SpotifyClientTest::refusedAccountLogsOut()
    {
        FakeSpotify server;
        server.playbackStatus = 403;
        SpotifyClient client(server.endpoints());
        QSignalSpy errors(&client, &SpotifyClient::errorOccurred);
        login(client);
        QTRY_COMPARE(errors.size(), 1);
        QVERIFY(!client.isLoggedIn());
    }

    void SpotifyClientTest::tooManyRequestsWaits()
    {
        FakeSpotify server;
        server.playbackStatus = 429;
        SpotifyClient client(server.endpoints());
        QSignalSpy errors(&client, &SpotifyClient::errorOccurred);
        login(client);
        QTRY_COMPARE(errors.size(), 1);
        QVERIFY(errors.first().first().toString().contains("7 s"));
        QVERIFY(client.isLoggedIn());
    }

    void SpotifyClientTest::logoutStopsPolling()
    {
        FakeSpotify server;
        server.playbackStatus = 204;
        SpotifyClient client(server.endpoints());
        QSignalSpy playback(&client, &SpotifyClient::playbackChanged);
        login(client);
        QTRY_COMPARE(playback.size(), 1);
        QTRY_COMPARE_WITH_TIMEOUT(server.playbackRequests, 2, 8000);  // vraagt vanzelf opnieuw
        client.logout();
        QTest::qWait(6000);
        QCOMPARE(server.playbackRequests, 2);
    }

    void SpotifyClientTest::buttonsControlSpotify()
    {
        FakeSpotify server;
        server.playbackStatus = 204;
        SpotifyClient client(server.endpoints());
        QSignalSpy errors(&client, &SpotifyClient::errorOccurred);
        login(client);
        QTRY_VERIFY(client.isLoggedIn());

        const QList<QPair<void (SpotifyClient::*)(), QByteArray>> actions{
            {&SpotifyClient::pause, "PUT /player/pause"},
            {&SpotifyClient::play, "PUT /player/play"},
            {&SpotifyClient::next, "POST /player/next"},
            {&SpotifyClient::previous, "POST /player/previous"}};
        for (const auto &[action, expected] : actions) {
            const qsizetype before = server.commands.size();
            (client.*action)();
            (client.*action)();  // dubbelklik: genegeerd zolang de eerste opdracht loopt
            QTRY_COMPARE(server.commands.size(), before + 1);
            QCOMPARE(server.commands.last(), expected);
            QTest::qWait(200);  // het antwoord laten aankomen voor de volgende opdracht
            QCOMPARE(server.commands.size(), before + 1);
        }
        QCOMPARE(errors.size(), 0);
    }

    void SpotifyClientTest::newTrackShowsQuicklyAfterSkip()
    {
        FakeSpotify server;
        server.playbackStatus = 204;
        SpotifyClient client(server.endpoints());
        QSignalSpy playback(&client, &SpotifyClient::playbackChanged);
        login(client);
        QTRY_COMPARE(playback.size(), 1);
        client.next();
        QTRY_COMPARE_WITH_TIMEOUT(playback.size(), 2, 2000);  // en niet pas na 5 seconden
    }

    void SpotifyClientTest::refusedCommandExplainsWhy_data()
    {
        QTest::addColumn<int>("status");
        QTest::addColumn<QByteArray>("body");
        QTest::addColumn<QString>("expected");
        QTest::newRow("geen apparaat") << 404 << QByteArray() << "Geen actief apparaat";
        QTest::newRow("geen vorig nummer") << 403 << QByteArray() << "Dat kan nu niet";
        QTest::newRow("geen premium") << 403
                                      << QByteArray("{\"error\":{\"reason\":\"PREMIUM_REQUIRED\"}}")
                                      << "Spotify Premium";
        QTest::newRow("te veel") << 429 << QByteArray() << "Te veel opdrachten";
        QTest::newRow("serverfout") << 500 << QByteArray() << "niet uitgevoerd";
    }

    void SpotifyClientTest::refusedCommandExplainsWhy()
    {
        QFETCH(int, status);
        QFETCH(QByteArray, body);
        QFETCH(QString, expected);
        FakeSpotify server;
        server.playbackStatus = 204;
        server.commandStatus = status;
        server.commandBody = body;
        SpotifyClient client(server.endpoints());
        QSignalSpy errors(&client, &SpotifyClient::errorOccurred);
        login(client);
        QTRY_VERIFY(client.isLoggedIn());
        client.previous();
        QTRY_COMPARE(errors.size(), 1);
        QVERIFY2(errors.first().first().toString().contains(expected),
                 qPrintable(errors.first().first().toString()));
        QVERIFY(client.isLoggedIn());  // een geweigerde opdracht verbreekt de verbinding niet
    }

    void SpotifyClientTest::commandsNeedLogin()
    {
        FakeSpotify server;
        SpotifyClient client(server.endpoints());
        client.play();
        QTest::qWait(200);
        QVERIFY(server.commands.isEmpty());
    }

}

QTEST_GUILESS_MAIN(wavelab::SpotifyClientTest)
#include "SpotifyClientTest.moc"
