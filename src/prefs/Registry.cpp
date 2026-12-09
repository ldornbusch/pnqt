#include "prefs/Registry.h"

#include "settings/Settings.h"

#include <QRegularExpression>
#include <QSettings>

#include <algorithm>

namespace Prefs {

QString Option::plainLabel() const
{
    QString s = label;
    s.remove(QRegularExpression(QStringLiteral("&(?!&)")));
    if (s.endsWith(QLatin1Char(':')))
        s.chop(1);
    return s.trimmed();
}

Registry &Registry::instance()
{
    static Registry r;
    return r;
}

Registry::Registry()
{
    declareOptions(*this);
}

void Registry::addPage(Page page)
{
    m_pages.push_back(std::move(page));
}

Option &Registry::addOption(Option option)
{
    Q_ASSERT(!this->option(option.id));
    m_options.push_back(std::move(option));
    return m_options.back();
}

const Page *Registry::page(const QString &id) const
{
    for (const Page &p : m_pages)
        if (p.id == id)
            return &p;
    return nullptr;
}

const Option *Registry::option(const QString &id) const
{
    for (const Option &o : m_options)
        if (o.id == id)
            return &o;
    return nullptr;
}

QList<const Option *> Registry::pageOptions(const QString &pageId) const
{
    QList<const Option *> list;
    for (const Option &o : m_options)
        if (o.page == pageId)
            list << &o;
    return list;
}

QVariant Registry::normalize(const Option &o, const QVariant &v) const
{
    switch (o.type) {
    case Type::Bool:
        if (v.typeId() == QMetaType::QString)   // QSettings reads "true"/"false"
            return v.toString() == QLatin1String("true") || v.toString() == QLatin1String("1");
        return v.toBool();
    case Type::Int: {
        bool ok = false;
        const int n = v.toInt(&ok);
        if (!ok)
            return o.def;
        return o.max > o.min ? std::clamp(n, o.min, o.max) : n;
    }
    case Type::String:
        return v.toString();
    case Type::Choice:
        for (const Choice &c : o.allChoices())
            if (c.value.toString() == v.toString())
                return c.value;
        return o.def;
    }
    return v;
}

QVariant Registry::value(const QString &id) const
{
    const Option *o = option(id);
    if (!o) {
        // A mistyped id must not pass as "off" or 0 without a word, also
        // not in a release build (tst_prefs checks every id in the code).
        qCritical("Prefs: there is no option \"%s\"", qPrintable(id));
        Q_ASSERT_X(o, "Prefs::value", qPrintable(id));
        return {};
    }
    const QVariant v = Settings::ini().value(o->key);
    return v.isValid() ? normalize(*o, v) : o->def;
}

bool Registry::isDefault(const QString &id) const
{
    const Option *o = option(id);
    return o && value(id) == o->def;
}

void Registry::setValue(const QString &id, const QVariant &v)
{
    const Option *o = option(id);
    if (!o)
        return;
    const QVariant n = normalize(*o, v);
    const QVariant old = value(id);
    Settings::ini().setValue(o->key, n);
    if (n != old)
        emit changed(id);
}

void Registry::reset(const QString &id)
{
    const Option *o = option(id);
    if (!o)
        return;
    const QVariant old = value(id);
    Settings::ini().remove(o->key);
    if (old != o->def)
        emit changed(id);
}

} // namespace Prefs
