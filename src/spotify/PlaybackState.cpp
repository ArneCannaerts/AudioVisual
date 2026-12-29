#include "spotify/PlaybackState.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStringList>
#include <stdexcept>

namespace wavelab {

    namespace {
        constexpr int kMinCoverWidth = 128;  // scherp genoeg voor de cover van 64 px bij 200% schaling

        // Spotify geeft dezelfde cover in meerdere formaten, de breedste eerst.
        // Kies de kleinste die groot genoeg is, zodat er niet onnodig veel gedownload wordt.
        QUrl chooseCover(const QJsonArray &images)
        {
            QUrl best;
            for (const QJsonValue &image : images) {
                if (best.isEmpty() || image["width"].toInt() >= kMinCoverWidth)
                    best = QUrl(image["url"].toString());
            }
            return best;
        }
    }

    PlaybackState PlaybackState::fromJson(const QByteArray &json)
    {
        const QJsonDocument document = QJsonDocument::fromJson(json);
        if (!document.isObject())
            throw std::runtime_error("Onverwacht antwoord van Spotify");

        PlaybackState state;
        state.isPlaying = document["is_playing"].toBool();
        state.progressMs = document["progress_ms"].toInt();

        const QJsonObject item = document["item"].toObject();
        if (item.isEmpty())
            return state;

        QString artist;
        QString album;
        QJsonArray images;
        if (item["type"].toString() == "episode") {  // podcast: de show neemt de plaats van de artiest in
            artist = item["show"]["name"].toString();
            images = item["images"].toArray();
        } else {
            QStringList names;
            for (const QJsonValue &entry : item["artists"].toArray())
                names << entry["name"].toString();
            artist = names.join(", ");
            album = item["album"]["name"].toString();
            images = item["album"]["images"].toArray();
        }

        state.track = Track(item["name"].toString(), artist, album, chooseCover(images),
                            QUrl(item["external_urls"]["spotify"].toString()),
                            item["duration_ms"].toInt());
        return state;
    }

}
