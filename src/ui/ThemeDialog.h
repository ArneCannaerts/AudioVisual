#pragma once
#include <QDialog>
#include <QStringList>
#include "theme/Theme.h"

class QFormLayout;
class QLabel;
class QLineEdit;
class QPushButton;

namespace wavelab {

    // Venster om zelf een thema te maken: een naam en vier kleuren.
    class ThemeDialog : public QDialog
    {
        Q_OBJECT
    public:
        // reservedNames: namen van ingebouwde thema's, die mag je niet overschrijven
        ThemeDialog(const Theme &start, const QStringList &reservedNames, QWidget *parent = nullptr);

        const Theme &theme() const;

    signals:
        void themeEdited(const wavelab::Theme &theme);  // bij elke wijziging, voor het live voorbeeld

    private:
        void addColorRow(QFormLayout *form, const QString &label, Color Theme::*color);
        void validateName();

        Theme m_theme;
        QStringList m_reservedNames;
        QLineEdit *m_nameEdit;
        QLabel *m_hint;
        QPushButton *m_saveButton;
    };

}
