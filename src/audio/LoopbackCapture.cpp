#include "audio/LoopbackCapture.h"
#include "miniaudio.h"
#include <QList>
#include <QDebug>

namespace wavelab {

    LoopbackCapture::LoopbackCapture(QObject *parent)
        : AudioCapture(parent)
    {
    }

    // Vereiste 24: 24.at least 2 destructors
    // Deze destructor stopt het audioapparaat. Anders zou miniaudio de callback blijven oproepen met
    // een pointer naar een object dat niet meer bestaat. De tweede is ~VisualizerWidget()
    // (OpenGL-resources vrijgeven terwijl de context actief is), de derde ~MainWindow() (de
    // analysethread stoppen).
    LoopbackCapture::~LoopbackCapture()
    {
        stop();
    }

    bool LoopbackCapture::start()
    {
        if (m_running)
            return true;

        // Vereiste 58: 58.useful (non trivial) usage of an external library (not Qt)
        // miniaudio (third_party/miniaudio) neemt via WASAPI-loopback het geluid op dat Windows
        // afspeelt. Qt heeft daar geen kant-en-klare klasse voor. De library levert ruwe
        // stereosamples op een eigen audiothread; dataCallback() maakt er mono van en geeft ze door
        // aan de FFT.
        ma_device_config config = ma_device_config_init(ma_device_type_loopback);
        config.capture.format = ma_format_f32;
        config.capture.channels = 2;
        config.sampleRate = 0;
        config.dataCallback = &LoopbackCapture::dataCallback;
        // Vereiste 28: 28.useful usage of "this" (if the code does not work without it)
        // miniaudio is een C-library en kan enkel een statische functie oproepen, die geen object
        // kent. Daarom geven we 'this' mee; dataCallback() haalt het terug uit pUserData en weet zo
        // welk object de samples moet doorgeven. Zonder 'this' kan de callback samplesReady() niet
        // versturen.
        config.pUserData = this;

        m_device = std::make_unique<ma_device>();
        if (ma_device_init(nullptr, &config, m_device.get()) != MA_SUCCESS) {
            m_device.reset();
            emit errorOccurred("Kon het afspeelapparaat niet openen voor loopback-capture.");
            return false;
        }

        m_sampleRate = static_cast<int>(m_device->sampleRate);

        if (ma_device_start(m_device.get()) != MA_SUCCESS) {
            ma_device_uninit(m_device.get());
            m_device.reset();
            emit errorOccurred("Kon de audio-capture niet starten.");
            return false;
        }

        m_running = true;
        return true;
    }

    void LoopbackCapture::stop()
    {
        if (m_device){
            ma_device_uninit(m_device.get());
            m_device.reset();
        }
        m_running = false;
    }

    bool LoopbackCapture::isRunning() const
    {
        return m_running;
    }

    int LoopbackCapture::sampleRate() const
    {
        return m_sampleRate;
    }

    void LoopbackCapture::dataCallback(ma_device *device, void *, const void *input, std::uint32_t frameCount){
        auto *self = static_cast<LoopbackCapture *>(device->pUserData);
        if (!self || !input)
            return;
        
        const float *in = static_cast<const float *>(input);

        QList<float> mono;
        mono.reserve(static_cast<qsizetype>(frameCount));
        for (std::uint32_t i = 0; i < frameCount; ++i)
            mono.append(0.5f * (in[2 * i] + in[2 * i + 1]));
        
        emit self->samplesReady(mono);
    }

}