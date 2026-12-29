#pragma once
#include <QByteArray>
#include "spotify/Track.h"

namespace wavelab {

    // Momentopname van wat er op Spotify speelt. Een ongeldige track betekent: er speelt niets
    // (of een reclameblok, waarvoor Spotify geen gegevens geeft).
    struct PlaybackState
    {
        Track track;
        bool isPlaying = false;
        int progressMs = 0;

        // Leest het JSON-antwoord van /me/player/currently-playing.
        // Gooit std::runtime_error als de tekst geen geldige JSON is.
        static PlaybackState fromJson(const QByteArray &json);
    };

}
