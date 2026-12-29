#include "effects/EffectFactory.h"
#include "effects/BarsEffect.h"
#include "effects/RadialEffect.h"

namespace wavelab {

    EffectFactory::EffectFactory()
    {
        // Vereiste 49: 49.useful usage of a lambda function
        // Elke lambda is een klein recept om één effect te maken. De factory bewaart ze en voert ze
        // pas uit als de gebruiker dat effect kiest. Een nieuw effect is zo één regel, zonder aparte
        // functie.
        registerEffect("Bars", [] { return std::make_unique<BarsEffect>(); });
        registerEffect("Radial", [] { return std::make_unique<RadialEffect>(); });
    }

    QStringList EffectFactory::names() const
    {
        return m_order;
    }

    std::unique_ptr<Effect> EffectFactory::create(const QString &name) const
    {
        const auto it = m_creators.find(name);
        if (it == m_creators.end())
            // Vereiste 46: 46.useful usage of nullptr
            // nullptr betekent hier: dit effect bestaat niet. MainWindow::onEffectChanged()
            // controleert daarop en houdt dan het huidige effect. Anders dan 0 of NULL is nullptr
            // altijd een pointer, nooit een getal.
            return nullptr;
        const Creator &creator = it->second;
        return creator();
    }

    void EffectFactory::registerEffect(const QString &name, Creator creator)
    {
        if (m_creators.emplace(name, std::move(creator)).second)
            m_order.append(name);
    }

}
