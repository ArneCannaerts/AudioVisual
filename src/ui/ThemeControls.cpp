#include "ui/ThemeControls.h"
#include "settings/AppSettings.h"
#include "theme/CoverTheme.h"
#include "ui/ThemeDialog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QHBoxLayout>
#include <QImage>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QStringList>
#include <algorithm>

namespace wavelab {

    ThemeControls::ThemeControls(QWidget *parent)
        : QWidget(parent), m_box(new QComboBox(this)),
          m_removeButton(new QPushButton("Verwijder", this)),
          m_followCover(new QCheckBox("Kleur van cover", this)), m_active(Theme::presets().front())
    {
        m_followCover->setToolTip("Neemt de kleuren over van de cover van het nummer op Spotify");
        auto *editButton = new QPushButton("Maak thema...", this);

        auto *layout = new QHBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->addWidget(new QLabel("Thema:", this));
        layout->addWidget(m_box);
        layout->addWidget(editButton);
        layout->addWidget(m_removeButton);
        layout->addStretch(1);
        layout->addWidget(m_followCover);

        fillBox(m_active.name);

        // activated komt enkel als de gebruiker zelf kiest. Dan wil die dat thema ook zien, dus
        // stopt het volgen van de cover.
        connect(m_box, &QComboBox::activated, this, [this] {
            m_followCover->setChecked(false);
            refresh();
        });
        connect(m_followCover, &QCheckBox::toggled, this, &ThemeControls::refresh);
        connect(editButton, &QPushButton::clicked, this, &ThemeControls::editTheme);
        connect(m_removeButton, &QPushButton::clicked, this, &ThemeControls::removeTheme);
    }

    void ThemeControls::restore(const AppSettings &settings)
    {
        m_customThemes = settings.customThemes();
        fillBox(settings.themeName());
        m_followCover->setChecked(settings.followCover());
        refresh();
    }

    void ThemeControls::store(AppSettings &settings) const
    {
        settings.setThemeName(selectedTheme().name);
        settings.setCustomThemes(m_customThemes);
        settings.setFollowCover(m_followCover->isChecked());
    }

    const Theme &ThemeControls::activeTheme() const
    {
        return m_active;
    }

    void ThemeControls::setCover(const QImage &cover)
    {
        // Leeg betekent: de nieuwe cover wordt nog gedownload. Even wachten, anders flitst het scherm.
        if (cover.isNull())
            return;
        m_coverTheme = themeFromCover(cover);
        refresh();
    }

    void ThemeControls::clearCover()
    {
        m_coverTheme.reset();
        refresh();
    }

    void ThemeControls::editTheme()
    {
        Theme start = m_active;
        start.name = isCustomSelected() && !m_followCover->isChecked() ? m_active.name : unusedName();
        QStringList reserved;
        for (const Theme &preset : Theme::presets())
            reserved << QString::fromStdString(preset.name);

        ThemeDialog dialog(start, reserved, this);
        connect(&dialog, &ThemeDialog::themeEdited, this, &ThemeControls::activate);
        if (dialog.exec() == QDialog::Accepted) {
            const Theme &created = dialog.theme();
            const auto existing = std::find_if(m_customThemes.begin(), m_customThemes.end(),
                                               [&](const Theme &t) { return t.name == created.name; });
            if (existing != m_customThemes.end())
                *existing = created;
            else
                m_customThemes.push_back(created);
            fillBox(created.name);
            m_followCover->setChecked(false);
            emit customThemesChanged();
        }
        refresh();  // na annuleren het voorbeeld ongedaan maken
    }

    void ThemeControls::removeTheme()
    {
        const std::string name = selectedTheme().name;
        const auto answer = QMessageBox::question(
            this, "Thema verwijderen", QString("\"%1\" verwijderen?").arg(QString::fromStdString(name)));
        if (answer != QMessageBox::Yes)
            return;
        m_customThemes.erase(m_customThemes.begin()
                             + (m_box->currentIndex() - static_cast<int>(Theme::presets().size())));
        fillBox(Theme::presets().front().name);
        refresh();
        emit customThemesChanged();
    }

    // De lijst toont eerst de ingebouwde en dan de eigen thema's, in dezelfde volgorde als de vectors
    void ThemeControls::fillBox(const std::string &selectedName)
    {
        m_box->clear();
        for (const Theme &theme : Theme::presets())
            m_box->addItem(QString::fromStdString(theme.name));
        for (const Theme &theme : m_customThemes)
            m_box->addItem(QString::fromStdString(theme.name));
        // Bestaat het thema niet meer, dan het standaardthema
        m_box->setCurrentIndex(std::max(0, m_box->findText(QString::fromStdString(selectedName),
                                                           Qt::MatchExactly | Qt::MatchCaseSensitive)));
    }

    void ThemeControls::refresh()
    {
        m_removeButton->setEnabled(isCustomSelected());
        activate(m_followCover->isChecked() && m_coverTheme ? *m_coverTheme : selectedTheme());
    }

    void ThemeControls::activate(const Theme &theme)
    {
        if (theme == m_active)
            return;
        m_active = theme;
        emit themeChanged(m_active);
    }

    const Theme &ThemeControls::selectedTheme() const
    {
        const std::size_t index = static_cast<std::size_t>(std::max(0, m_box->currentIndex()));
        const std::vector<Theme> &presets = Theme::presets();
        return index < presets.size() ? presets[index] : m_customThemes[index - presets.size()];
    }

    bool ThemeControls::isCustomSelected() const
    {
        return m_box->currentIndex() >= static_cast<int>(Theme::presets().size());
    }

    std::string ThemeControls::unusedName() const
    {
        const QString base = "Mijn thema";
        QString name = base;
        for (int i = 2; m_box->findText(name) >= 0; ++i)
            name = QString("%1 %2").arg(base).arg(i);
        return name.toStdString();
    }

}
