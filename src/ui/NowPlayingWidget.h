#pragma once
#include <QElapsedTimer>
#include <QTimer>
#include <QWidget>
#include "spotify/PlaybackState.h"

class QImage;
class QLabel;
class QProgressBar;
class QPushButton;
class QToolButton;

namespace wavelab {

    // Balk met het nummer dat op Spotify speelt: cover, titel, artiest, album, voortgang en
    // knoppen om te bedienen. Praat zelf niet met Spotify, dat doet SpotifyClient.
    class NowPlayingWidget : public QWidget
    {
        Q_OBJECT
    public:
        explicit NowPlayingWidget(QWidget *parent = nullptr);

        void showDisconnected();
        void showConnecting();
        void showPlayback(const PlaybackState &state);
        void setCover(const QImage &cover);

    signals:
        void connectClicked();
        void disconnectClicked();
        void playClicked();
        void pauseClicked();
        void nextClicked();
        void previousClicked();

    protected:
        void resizeEvent(QResizeEvent *event) override;
        void changeEvent(QEvent *event) override;

    private:
        void setConnected(bool connected);
        void showMessage(const QString &message);
        void updateTexts();
        void updateProgress();
        void updateControls();
        QToolButton *addControl(const QString &name);

        QLabel *m_cover;
        QLabel *m_title;
        QLabel *m_details;
        QLabel *m_time;
        QProgressBar *m_progress;
        QWidget *m_controls;
        QToolButton *m_previous;
        QToolButton *m_playPause;
        QToolButton *m_next;
        QPushButton *m_button;

        PlaybackState m_state;
        QString m_message;              // getoond als er geen nummer is
        QElapsedTimer m_sinceUpdate;    // om de voortgang tussen twee updates te laten doorlopen
        QTimer m_progressTimer;
        bool m_connected = false;
    };

}
