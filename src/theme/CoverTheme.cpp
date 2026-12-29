#include "theme/CoverTheme.h"

#include <QColor>
#include <QImage>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace wavelab {

    namespace {
        constexpr int kSampleSize = 48;            // de cover verkleinen: sneller en minder ruis
        constexpr int kHueBins = 24;               // kleurencirkel in stukken van 15 graden
        constexpr int kMinHueDistance = 3;         // zo ver (in stukken) moet de tweede kleur liggen
        constexpr float kMinSecondShare = 0.1f;    // en zo sterk aanwezig zijn t.o.v. de eerste
        constexpr float kMinColorfulness = 0.03f;  // daaronder is het een zwart-witcover

        struct HueBin
        {
            float weight = 0.0f;
            float saturation = 0.0f;  // gewogen som
        };

        int hueDistance(int a, int b)
        {
            const int distance = std::abs(a - b);
            return std::min(distance, kHueBins - distance);
        }

        Color fromHsv(float hue, float saturation, float value)
        {
            const QColor color = QColor::fromHsvF(hue - std::floor(hue), saturation, value);
            return Color(static_cast<std::uint8_t>(color.red()), static_cast<std::uint8_t>(color.green()),
                         static_cast<std::uint8_t>(color.blue()));
        }
    }

    Theme themeFromCover(const QImage &cover)
    {
        const Theme gray{"Cover", Color(0x141414), Color(0x4A4A4A), Color(0xB0B0B0), Color(0xFFFFFF)};
        if (cover.isNull())
            return gray;

        // Histogram van de kleurtinten. Felle pixels tellen zwaarder: die bepalen hoe een cover
        // eruitziet, ook als het grootste deel zwart of wit is.
        std::array<HueBin, kHueBins> bins;
        float total = 0.0f;
        const QImage small = cover.scaled(kSampleSize, kSampleSize, Qt::IgnoreAspectRatio,
                                          Qt::SmoothTransformation);
        for (int y = 0; y < small.height(); ++y) {
            for (int x = 0; x < small.width(); ++x) {
                const QColor pixel = small.pixelColor(x, y);
                const float saturation = pixel.hsvSaturationF();
                const float weight = saturation * saturation * pixel.valueF();
                if (pixel.hsvHueF() < 0.0f)  // grijs heeft geen tint
                    continue;
                HueBin &bin = bins[static_cast<std::size_t>(pixel.hsvHueF() * kHueBins) % kHueBins];
                bin.weight += weight;
                bin.saturation += weight * saturation;
                total += weight;
            }
        }
        if (total / static_cast<float>(small.width() * small.height()) < kMinColorfulness)
            return gray;

        int first = 0;
        for (int i = 1; i < kHueBins; ++i) {
            if (bins[i].weight > bins[first].weight)
                first = i;
        }
        int second = -1;
        for (int i = 0; i < kHueBins; ++i) {
            if (hueDistance(i, first) >= kMinHueDistance
                && bins[i].weight >= kMinSecondShare * bins[first].weight
                && (second < 0 || bins[i].weight > bins[second].weight))
                second = i;
        }

        const auto hueOf = [](int bin) { return (static_cast<float>(bin) + 0.5f) / kHueBins; };
        const float hue = hueOf(first);
        // Heeft de cover maar één kleur, neem dan een verwante tint voor de luide tonen
        const float accentHue = second >= 0 ? hueOf(second) : hue + 0.12f;
        const float saturation =
            std::clamp(bins[first].saturation / bins[first].weight, 0.45f, 0.85f);

        return {"Cover", fromHsv(hue, saturation * 0.7f, 0.11f), fromHsv(hue, saturation, 0.45f),
                fromHsv(hue, saturation, 0.9f), fromHsv(accentHue, saturation, 1.0f)};
    }

}
