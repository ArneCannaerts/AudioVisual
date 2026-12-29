#pragma once
#include "theme/Theme.h"

class QImage;

namespace wavelab {

    // Maakt een thema met de opvallendste kleuren van een albumcover.
    // De helderheid ligt vast, zodat de balken op elke cover goed zichtbaar blijven.
    Theme themeFromCover(const QImage &cover);

}
