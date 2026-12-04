#include "help/HelpIndex.h"

#include <QSet>

#include "prefs/Registry.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QLocale>
#include <QRegularExpression>

#include <algorithm>

namespace Help {

QList<QPair<QString, QString>> categories()
{
    return {{QString(), QCoreApplication::translate("Help", "Overview")},
            {QStringLiteral("menus"), QCoreApplication::translate("Help", "Menus")},
            {QStringLiteral("dialogs"), QCoreApplication::translate("Help", "Dialogs")},
            {QStringLiteral("panes"), QCoreApplication::translate("Help", "Panes")},
            {QStringLiteral("windows"), QCoreApplication::translate("Help", "Windows and bars")},
            {QStringLiteral("options"), QCoreApplication::translate("Help", "Options")},
            {QStringLiteral("guides"), QCoreApplication::translate("Help", "Guides")}};
}

Index &Index::instance()
{
    static Index index;
    return index;
}

QString Index::resolvedLanguage(const QString &root)
{
    QString lang = Prefs::Registry::instance().option(QStringLiteral("interface.language"))
                       ? Prefs::text(QStringLiteral("interface.language"))
                       : QString();
    if (lang.isEmpty() || lang == QLatin1String("auto")) {
        lang = QLocale().name().section(QLatin1Char('_'), 0, 0);
        if (!QDir(root + QLatin1Char('/') + lang).exists())
            lang = QStringLiteral("en");
    }
    return lang;
}

void Index::load(const QString &language, const QString &root)
{
    m_language = language.isEmpty() ? resolvedLanguage(root) : language;
    m_pages.clear();
    m_entryPage.clear();
    m_uiPage.clear();
    // English first, then the language over it.
    QStringList langs{QStringLiteral("en")};
    if (m_language != QLatin1String("en"))
        langs << m_language;
    for (const QString &lang : std::as_const(langs)) {
        const QString base = root + QLatin1Char('/') + lang;
        QDirIterator it(base, {QStringLiteral("*.md")}, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString file = it.next();
            QString path = QDir(base).relativeFilePath(file);
            path.chop(3);
            QFile f(file);
            if (!f.open(QIODevice::ReadOnly))
                continue;
            Page p = parse(path, QString::fromUtf8(f.readAll()));
            p.language = lang;
            m_pages.insert(path, p);
        }
    }
    for (const Page &p : std::as_const(m_pages)) {
        for (const Entry &e : p.entries)
            m_entryPage.insert(e.id, p.path);
        for (const QString &u : p.ui)
            m_uiPage.insert(u, p.path);
    }
}

QList<const Page *> Index::pages() const
{
    QList<const Page *> out;
    for (const Page &p : m_pages)
        out << &p;
    QStringList order;
    for (const auto &c : categories())
        order << c.first;
    std::sort(out.begin(), out.end(), [&order](const Page *a, const Page *b) {
        const int ca = int(order.indexOf(a->category)), cb = int(order.indexOf(b->category));
        if (ca != cb)
            return ca < cb;
        if (a->order != b->order)
            return a->order < b->order;
        return a->title.compare(b->title, Qt::CaseInsensitive) < 0;
    });
    return out;
}

const Page *Index::page(const QString &path) const
{
    const auto it = m_pages.constFind(path);
    return it == m_pages.cend() ? nullptr : &*it;
}

const Entry *Index::entry(const QString &id, const QStringList &context) const
{
    const QStringList paths = m_entryPage.values(id);
    if (paths.isEmpty())
        return nullptr;
    const Page *p = nullptr;
    for (const QString &path : paths)
        if (const Page *candidate = page(path))
            for (const QString &c : context)
                if (candidate->ui.contains(c))
                    p = candidate;
    if (!p) {   // no match: the first in contents order
        for (const Page *candidate : pages())
            if (paths.contains(candidate->path)) {
                p = candidate;
                break;
            }
    }
    if (!p)
        return nullptr;
    for (const Entry &e : p->entries)
        if (e.id == id)
            return &e;
    return nullptr;
}

const Page *Index::pageForUi(const QString &uiId) const
{
    return page(m_uiPage.value(uiId));
}

Page Index::parse(const QString &path, const QString &markdown)
{
    Page p;
    p.path = path;
    p.category = path.contains(QLatin1Char('/')) ? path.section(QLatin1Char('/'), 0, 0) : QString();
    p.markdown = markdown;
    static const QRegularExpression marker(QStringLiteral("^<!--\\s*(\\w+)\\s*:\\s*(.*?)\\s*-->\\s*$"));
    static const QRegularExpression heading(QStringLiteral("^(#{1,6})\\s+(.*?)\\s*$"));
    const QStringList lines = markdown.split(QLatin1Char('\n'));
    // The entries the text belongs to: one heading can stand for several ids
    // ("<!-- id: a, b -->"), each gets an entry with the same text.
    qsizetype current = -1, currentCount = 0;
    QStringList pendingIds;
    int currentLevel = 0;
    for (const QString &raw : lines) {
        const QString line = raw.trimmed();
        if (const QRegularExpressionMatch m = marker.match(line); m.hasMatch()) {
            const QString key = m.captured(1), value = m.captured(2);
            if (key == QLatin1String("ui")) {
                for (const QString &u : value.split(QLatin1Char(','), Qt::SkipEmptyParts))
                    p.ui << u.trimmed();
            } else if (key == QLatin1String("id")) {
                pendingIds.clear();
                for (const QString &id : value.split(QLatin1Char(','), Qt::SkipEmptyParts))
                    pendingIds << id.trimmed();
                current = -1;
            } else if (key == QLatin1String("order")) {
                p.order = value.toInt();
            }
            continue;
        }
        if (const QRegularExpressionMatch h = heading.match(raw); h.hasMatch()) {
            const int level = int(h.captured(1).size());
            if (level == 1 && p.title.isEmpty()) {
                p.title = h.captured(2);
                current = -1;
                continue;
            }
            if (!pendingIds.isEmpty()) {
                current = p.entries.size();
                currentCount = pendingIds.size();
                for (const QString &id : std::as_const(pendingIds))
                    p.entries.append(Entry{id, h.captured(2), QString(), path});
                currentLevel = level;
                pendingIds.clear();
                continue;
            }
            if (current >= 0 && level <= currentLevel)
                current = -1;
        }
        if (current >= 0)
            for (qsizetype i = current; i < current + currentCount; ++i)
                p.entries[i].text += raw + QLatin1Char('\n');
    }
    for (Entry &e : p.entries)
        e.text = e.text.trimmed();
    if (p.title.isEmpty())
        p.title = path.section(QLatin1Char('/'), -1);
    return p;
}

QString Index::displayMarkdown(const QString &markdown)
{
    static const QRegularExpression comments(QStringLiteral("<!--.*?-->\\s*\\n?"),
                                             QRegularExpression::DotMatchesEverythingOption);
    QString out = markdown;
    out.remove(comments);
    return out;
}

QString Index::anchor(const QString &heading)
{
    QString a = heading.toLower().trimmed();
    static const QRegularExpression drop(QStringLiteral("[^\\w\\- ]"), QRegularExpression::UseUnicodePropertiesOption);
    a.remove(drop);
    a.replace(QLatin1Char(' '), QLatin1Char('-'));
    return a;
}

QList<Hit> Index::search(const QString &query, int max) const
{
    const QStringList words = query.toLower().split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
    QList<Hit> hits;
    if (words.isEmpty())
        return hits;
    auto score = [&words](const QString &title, const QString &id, const QString &text) {
        const QString t = title.toLower(), i = id.toLower(), x = text.toLower();
        int s = 0;
        for (const QString &w : words) {
            if (t.contains(w))
                s += 10;
            else if (i.contains(w))
                s += 6;
            else if (x.contains(w))
                s += 2;
            else
                return 0;   // every word must match somewhere
        }
        return s;
    };
    auto snippet = [](const QString &text) {
        QString s = displayMarkdown(text).simplified();
        return s.size() > 160 ? s.left(157) + QStringLiteral("...") : s;
    };
    for (const Page &p : m_pages) {
        if (const int s = score(p.title, p.path, QString()); s > 0)
            hits << Hit{p.path, QString(), p.title, snippet(displayMarkdown(p.markdown).section(QLatin1Char('\n'), 1, 4)), s + 5};
        for (const Entry &e : p.entries)
            if (const int s = score(e.title, e.id, e.text); s > 0)
                hits << Hit{p.path, e.id, e.title, snippet(e.text), s};
    }
    std::stable_sort(hits.begin(), hits.end(), [](const Hit &a, const Hit &b) { return a.score > b.score; });
    // An entry for several ids shows once (its best match).
    QSet<QString> seen;
    hits.erase(std::remove_if(hits.begin(), hits.end(),
                              [&seen](const Hit &h) {
                                  const QString key = h.page + QLatin1Char('\n') + h.title;
                                  if (h.id.isEmpty() || !seen.contains(key)) {
                                      seen.insert(key);
                                      return false;
                                  }
                                  return true;
                              }),
               hits.end());
    if (hits.size() > max)
        hits.resize(max);
    return hits;
}

} // namespace Help
