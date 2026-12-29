#pragma once
#include "effects/Effect.h"

#include <QStringList>
#include <functional>
#include <map>
#include <memory>

namespace wavelab {

    // Factory-pattern: maakt effecten aan op basis van hun naam.
    // Een nieuw effect toevoegen = één regel in de constructor.
    class EffectFactory
    {
    public:
        using Creator = std::function<std::unique_ptr<Effect>()>;

        EffectFactory();

        QStringList names() const;
        std::unique_ptr<Effect> create(const QString &name) const;  // nullptr als onbekend

    private:
        void registerEffect(const QString &name, Creator creator);

        // Vereiste 45: 45.useful container class
        // std::map koppelt elke naam aan de functie die het effect maakt. create() zoekt rechtstreeks
        // op naam, zonder reeks if/else, en een naam kan maar één keer voorkomen. Omdat een map
        // alfabetisch sorteert, houdt m_order de volgorde voor de keuzelijst bij.
        std::map<QString, Creator> m_creators;
        QStringList m_order;  // volgorde zoals getoond in de UI
    };

}
