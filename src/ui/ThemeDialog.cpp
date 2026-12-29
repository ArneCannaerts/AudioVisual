#include "ui/ThemeDialog.h"
#include "ui/ThemePalette.h"

#include <QColorDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QPixmap>
#include <QPushButton>
#include <QVBoxLayout>

namespace wavelab {

    namespace {
        constexpr int kMaxNameLength = 30;

        void showColor(QPushButton *button, const Color &color)
        {
            QPixmap swatch(32, 16);
            swatch.fill(toQColor(color));
            button->setIconSize(swatch.size());
            button->setIcon(QIcon(swatch));
            button->setText(toQColor(color).name());
        }
    }

    ThemeDialog::ThemeDialog(const Theme &start, const QStringList &reservedNames, QWidget *parent)
        : QDialog(parent), m_theme(start), m_reservedNames(reservedNames),
          m_nameEdit(new QLineEdit(QString::fromStdString(start.name), this)), m_hint(new QLabel(this))
    {
        setWindowTitle("Thema maken");
        m_nameEdit->setMaxLength(kMaxNameLength);

        auto *form = new QFormLayout;
        form->addRow("Naam:", m_nameEdit);
        addColorRow(form, "Achtergrond:", &Theme::background);
        addColorRow(form, "Onderkant:", &Theme::base);
        addColorRow(form, "Stille tonen:", &Theme::low);
        addColorRow(form, "Luide tonen:", &Theme::high);

        auto *buttons = new QDialogButtonBox(this);
        m_saveButton = buttons->addButton("Bewaren", QDialogButtonBox::AcceptRole);
        buttons->addButton("Annuleren", QDialogButtonBox::RejectRole);
        connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
        connect(m_nameEdit, &QLineEdit::textChanged, this, &ThemeDialog::validateName);

        auto *layout = new QVBoxLayout(this);
        layout->addLayout(form);
        layout->addWidget(m_hint);
        layout->addWidget(buttons);
        validateName();
    }

    const Theme &ThemeDialog::theme() const
    {
        return m_theme;
    }

    // 'color' wijst aan welke van de vier kleuren van Theme bij deze knop hoort
    void ThemeDialog::addColorRow(QFormLayout *form, const QString &label, Color Theme::*color)
    {
        auto *button = new QPushButton(this);
        button->setAutoDefault(false);  // Enter in het naamveld moet bewaren, geen kleur openen
        showColor(button, m_theme.*color);
        form->addRow(label, button);
        connect(button, &QPushButton::clicked, this, [this, button, color] {
            const QColor chosen = QColorDialog::getColor(toQColor(m_theme.*color), this, "Kies een kleur");
            if (!chosen.isValid())  // geannuleerd
                return;
            m_theme.*color = fromQColor(chosen);
            showColor(button, m_theme.*color);
            emit themeEdited(m_theme);
        });
    }

    void ThemeDialog::validateName()
    {
        const QString name = m_nameEdit->text().trimmed();
        const bool reserved = m_reservedNames.contains(name, Qt::CaseInsensitive);
        m_theme.name = name.toStdString();
        m_hint->setText(reserved ? "Deze naam is van een ingebouwd thema." : "");
        m_saveButton->setEnabled(!name.isEmpty() && !reserved);
    }

}
