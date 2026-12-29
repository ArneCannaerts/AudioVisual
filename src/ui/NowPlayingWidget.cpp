#include "ui/NowPlayingWidget.h"

#include <QEvent>
#include <QHBoxLayout>
#include <QIcon>
#include <QImage>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QProgressBar>
#include <QPushButton>
#include <QStringList>
#include <QToolButton>
#include <QVBoxLayout>
#include <algorithm>

namespace wavelab {

    namespace {
        constexpr int kCoverSize = 64;
        constexpr int kCoverRadius = 4;  // afronding die Spotify voorschrijft

        enum class Symbol { Previous, Play, Pause, Next };

        // Zelf getekend in de tekstkleur: de standaardpictogrammen van Qt zijn donker en vallen weg
        // op een donker thema
        QIcon makeIcon(Symbol symbol, const QColor &color, qreal ratio)
        {
            constexpr int size = 20;
            QPixmap pixmap(qRound(size * ratio), qRound(size * ratio));
            pixmap.setDevicePixelRatio(ratio);
            pixmap.fill(Qt::transparent);

            QPainter painter(&pixmap);
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setPen(Qt::NoPen);
            painter.setBrush(color);
            if (symbol == Symbol::Previous) {  // het spiegelbeeld van Next
                painter.translate(size, 0);
                painter.scale(-1, 1);
            }
            switch (symbol) {
            case Symbol::Play:
                painter.drawPolygon(QPolygonF({{5, 3}, {17, 10}, {5, 17}}));
                break;
            case Symbol::Pause:
                painter.drawRect(4, 3, 4, 14);
                painter.drawRect(12, 3, 4, 14);
                break;
            case Symbol::Previous:
            case Symbol::Next:
                painter.drawPolygon(QPolygonF({{3, 4}, {13, 10}, {3, 16}}));
                painter.drawRect(14, 4, 3, 12);
                break;
            }
            painter.end();
            return QIcon(pixmap);
        }

        QString formatTime(int ms)
        {
            const int seconds = ms / 1000;
            return QString("%1:%2").arg(seconds / 60).arg(seconds % 60, 2, 10, QChar('0'));
        }
    }

    NowPlayingWidget::NowPlayingWidget(QWidget *parent)
        : QWidget(parent), m_cover(new QLabel(this)), m_title(new QLabel(this)),
          m_details(new QLabel(this)), m_time(new QLabel(this)),
          m_progress(new QProgressBar(this)), m_controls(new QWidget(this)),
          m_button(new QPushButton(this))
    {
        setMinimumHeight(kCoverSize);  // de balk verspringt niet als de cover verdwijnt
        m_cover->setFixedSize(kCoverSize, kCoverSize);
        m_button->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);

        QFont bold = m_title->font();
        bold.setBold(true);
        m_title->setFont(bold);
        m_title->setOpenExternalLinks(true);  // klik op de titel opent het nummer in Spotify
        m_details->setTextFormat(Qt::PlainText);
        // Lange titels worden afgekort in plaats van het venster breder te duwen
        for (QLabel *label : {m_title, m_details}) {
            label->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
            label->setMinimumWidth(1);
        }

        m_progress->setTextVisible(false);
        m_progress->setFixedHeight(6);

        auto *progressRow = new QHBoxLayout;
        progressRow->addWidget(m_progress, 1);
        progressRow->addWidget(m_time);

        auto *texts = new QVBoxLayout;
        texts->setSpacing(2);
        texts->addWidget(m_title);
        texts->addWidget(m_details);
        texts->addLayout(progressRow);

        auto *controlsLayout = new QHBoxLayout(m_controls);
        controlsLayout->setContentsMargins(0, 0, 0, 0);
        controlsLayout->setSpacing(2);
        m_previous = addControl("Vorig nummer");
        m_playPause = addControl("Afspelen");
        m_next = addControl("Volgend nummer");
        connect(m_previous, &QToolButton::clicked, this, &NowPlayingWidget::previousClicked);
        connect(m_next, &QToolButton::clicked, this, &NowPlayingWidget::nextClicked);
        connect(m_playPause, &QToolButton::clicked, this, [this] {
            if (m_state.isPlaying)
                emit pauseClicked();
            else
                emit playClicked();
        });

        auto *layout = new QHBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->addWidget(m_cover);
        layout->addLayout(texts, 1);
        layout->addWidget(m_controls);
        layout->addWidget(m_button);

        connect(m_button, &QPushButton::clicked, this, [this] {
            if (m_connected)
                emit disconnectClicked();
            else
                emit connectClicked();
        });
        m_progressTimer.setInterval(500);
        connect(&m_progressTimer, &QTimer::timeout, this, &NowPlayingWidget::updateProgress);

        showDisconnected();
    }

    void NowPlayingWidget::showDisconnected()
    {
        setConnected(false);
        showMessage("Niet verbonden met Spotify");
    }

    void NowPlayingWidget::showConnecting()
    {
        setConnected(false);  // de knop blijft bruikbaar als je de browser per ongeluk sluit
        showMessage("Meld je aan in je browser...");
    }

    void NowPlayingWidget::showPlayback(const PlaybackState &state)
    {
        setConnected(true);
        if (!state.track.isValid()) {
            showMessage("Er speelt niets op Spotify");
            return;
        }
        m_state = state;
        m_sinceUpdate.start();
        m_progress->setRange(0, std::max(1, state.track.durationMs()));
        m_progress->show();
        m_time->show();
        m_controls->show();
        updateControls();
        updateTexts();
        updateProgress();
        if (state.isPlaying)
            m_progressTimer.start();
        else
            m_progressTimer.stop();
    }

    void NowPlayingWidget::setCover(const QImage &cover)
    {
        m_cover->setVisible(!cover.isNull());
        if (cover.isNull()) {
            m_cover->clear();
            return;
        }

        // In echte schermpixels tekenen, anders is de cover wazig bij Windows-schaling
        const qreal ratio = devicePixelRatioF();
        const int size = qRound(kCoverSize * ratio);
        const QImage scaled = cover.scaled(size, size, Qt::KeepAspectRatio, Qt::SmoothTransformation);

        QPixmap rounded(size, size);
        rounded.fill(Qt::transparent);
        QPainter painter(&rounded);
        painter.setRenderHint(QPainter::Antialiasing);
        const QRect target((size - scaled.width()) / 2, (size - scaled.height()) / 2,
                           scaled.width(), scaled.height());
        QPainterPath path;
        path.addRoundedRect(target, kCoverRadius * ratio, kCoverRadius * ratio);
        painter.setClipPath(path);
        painter.drawImage(target.topLeft(), scaled);
        painter.end();

        rounded.setDevicePixelRatio(ratio);
        m_cover->setPixmap(rounded);
    }

    void NowPlayingWidget::resizeEvent(QResizeEvent *event)
    {
        QWidget::resizeEvent(event);
        updateTexts();
    }

    void NowPlayingWidget::changeEvent(QEvent *event)
    {
        QWidget::changeEvent(event);
        if (event->type() == QEvent::PaletteChange) {
            updateTexts();  // de kleur van de titel zit in de tekst zelf
            updateControls();
        }
    }

    void NowPlayingWidget::setConnected(bool connected)
    {
        m_connected = connected;
        m_button->setText(connected ? "Verbreek" : "Verbind met Spotify");
    }

    void NowPlayingWidget::showMessage(const QString &message)
    {
        m_state = PlaybackState{};
        m_message = message;
        m_progressTimer.stop();
        m_progress->hide();
        m_time->hide();
        m_controls->hide();
        setCover(QImage());
        updateTexts();
    }

    void NowPlayingWidget::updateTexts()
    {
        layout()->activate();  // eerst de nieuwe breedtes berekenen, dan pas afkorten
        const Track &track = m_state.track;
        const bool hasTrack = track.isValid();
        const QString title = hasTrack ? track.title() : m_message;
        const QString shownTitle =
            m_title->fontMetrics().elidedText(title, Qt::ElideRight, m_title->width());
        if (hasTrack && track.spotifyUrl().isValid()) {
            // Escapen: een titel met < of & mag geen opmaak worden
            m_title->setTextFormat(Qt::RichText);
            m_title->setText(QString("<a href=\"%1\" style=\"color:%2; text-decoration:none\">%3</a>")
                                 .arg(track.spotifyUrl().toString(QUrl::FullyEncoded).toHtmlEscaped(),
                                      palette().color(QPalette::WindowText).name(),
                                      shownTitle.toHtmlEscaped()));
        } else {
            m_title->setTextFormat(Qt::PlainText);
            m_title->setText(shownTitle);
        }

        QStringList parts;
        if (hasTrack) {
            for (const QString &part : {track.artist(), track.album(), QString("via Spotify")}) {
                if (!part.isEmpty())
                    parts << part;
            }
        }
        const QString details = parts.join(" · ");
        m_details->setText(m_details->fontMetrics().elidedText(details, Qt::ElideRight,
                                                               m_details->width()));
        m_title->setToolTip(title.toHtmlEscaped());
        m_details->setToolTip(details.toHtmlEscaped());
    }

    QToolButton *NowPlayingWidget::addControl(const QString &name)
    {
        auto *button = new QToolButton(m_controls);
        button->setAutoRaise(true);
        button->setIconSize(QSize(20, 20));
        button->setToolTip(name);
        button->setAccessibleName(name);
        m_controls->layout()->addWidget(button);
        return button;
    }

    void NowPlayingWidget::updateControls()
    {
        const QColor color = palette().color(QPalette::ButtonText);
        const qreal ratio = devicePixelRatioF();
        const QString action = m_state.isPlaying ? "Pauzeren" : "Afspelen";
        m_previous->setIcon(makeIcon(Symbol::Previous, color, ratio));
        m_next->setIcon(makeIcon(Symbol::Next, color, ratio));
        m_playPause->setIcon(
            makeIcon(m_state.isPlaying ? Symbol::Pause : Symbol::Play, color, ratio));
        m_playPause->setToolTip(action);
        m_playPause->setAccessibleName(action);
    }

    void NowPlayingWidget::updateProgress()
    {
        const int duration = m_state.track.durationMs();
        int position = m_state.progressMs;
        if (m_state.isPlaying)
            position += static_cast<int>(m_sinceUpdate.elapsed());
        position = std::clamp(position, 0, std::max(0, duration));

        m_progress->setValue(position);
        const QString time = formatTime(position) + " / " + formatTime(duration);
        m_time->setText(m_state.isPlaying ? time : time + " (gepauzeerd)");
    }

}
