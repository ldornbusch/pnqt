#include "schemes/PnSchemeImport.h"

#include "prefs/ColourPair.h"

#include "schemes/Scheme.h"
#include "schemes/SchemeRegistry.h"
#include "settings/Settings.h"

#include <ILexer.h>
#include <Lexilla.h>
#include "schemes/lexers/Lexers.h"

#include <QColor>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSaveFile>
#include <QTextStream>
#include <QXmlStreamReader>

#include <map>
#include <tuple>
#include <memory>

namespace PnSchemeImport {

namespace {

// A small element tree (the files are small).
struct El {
    QString name;
    QHash<QString, QString> attrs;
    QString text;
    std::vector<El> children;

    QString attr(const char *key) const { return attrs.value(QString::fromLatin1(key)); }
};

bool readTree(const QByteArray &xml, El *root, QString *error)
{
    QXmlStreamReader r(xml);
    std::vector<El *> stack{root};
    while (!r.atEnd()) {
        r.readNext();
        if (r.isStartElement()) {
            El el;
            el.name = r.name().toString();
            for (const QXmlStreamAttribute &a : r.attributes())
                el.attrs.insert(a.name().toString(), a.value().toString());
            stack.back()->children.push_back(std::move(el));
            stack.push_back(&stack.back()->children.back());
        } else if (r.isEndElement()) {
            stack.pop_back();
        } else if (r.isCharacters() && !r.isWhitespace()) {
            stack.back()->text += r.text().toString() + QLatin1Char(' ');
        } else if (r.isCharacters()) {
            stack.back()->text += QLatin1Char(' ');
        }
    }
    if (r.hasError()) {
        *error = QStringLiteral("line %1: %2").arg(r.lineNumber()).arg(r.errorString());
        return false;
    }
    return true;
}

const El *child(const El &el, const char *name)
{
    for (const El &c : el.children)
        if (c.name == QLatin1String(name))
            return &c;
    return nullptr;
}

// PN style class -> our role.
QString roleForClass(const QString &cls)
{
    static const QHash<QString, QString> map{
        {"default", "default"},       {"whitespace", "default"},     {"comment", "comment"},
        {"commentline", "comment"},   {"commentbox", "comment"},     {"commentdoc", "comment.doc"},
        {"keyword", "keyword"},       {"keyword2", "keyword"},       {"string", "string"},
        {"character", "string"},      {"unclosedstring", "string"},  {"number", "number"},
        {"operator", "operator"},     {"preprocessor", "preprocessor"}, {"error", "error"},
        {"tag", "tag"},               {"unknowntag", "tag"},         {"attribute", "attribute"},
        {"unknownattribute", "attribute"}, {"identifier", "identifier"}, {"function", "function"},
        {"class", "class"},           {"variable", "variable"},
    };
    return map.value(cls.toLower());
}

// From a PN style name ("Comment Doc", "Back Ticks") when it has no class.
QString roleForName(const QString &styleName)
{
    const QString n = styleName.toLower();
    static const QList<std::pair<QStringList, const char *>> rules{
        {{"comment doc", "doc comment", "documentation"}, "comment.doc"},
        {{"comment"}, "comment"},
        {{"regex", "regular expression"}, "regex"},
        {{"string", "char", "quote", "heredoc", "here-doc", "back tick"}, "string"},
        {{"number", "numeric"}, "number"},
        {{"keyword", "word"}, "keyword"},
        {{"operator"}, "operator"},
        {{"preproc", "directive", "pragma"}, "preprocessor"},
        {{"attribute"}, "attribute"},
        {{"tag"}, "tag"},
        {{"entity"}, "entity"},
        {{"error", "bad"}, "error"},
        {{"variable"}, "variable"},
        {{"identifier"}, "identifier"},
        {{"function"}, "function"},
        {{"class"}, "class"},
        {{"type"}, "type"},
        {{"label"}, "label"},
        {{"constant"}, "constant"},
        {{"default", "whitespace"}, "default"},
    };
    for (const auto &[words, role] : rules)
        for (const QString &w : words)
            if (n.contains(w))
                return QString::fromLatin1(role);
    return {};
}

QString tomlString(const QString &s)
{
    QString out = s;
    out.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
    out.replace(QLatin1Char('"'), QStringLiteral("\\\""));
    return QLatin1Char('"') + out + QLatin1Char('"');
}

QString tomlKey(const QString &key)
{
    static const QRegularExpression bare(QStringLiteral("^[A-Za-z0-9_-]+$"));
    return bare.match(key).hasMatch() ? key : tomlString(key);
}

// Keyword text wrapped at ~90 columns, as a multi-line string.
QString tomlWords(const QString &words)
{
    const QStringList list = words.simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (list.join(QLatin1Char(' ')).size() <= 70)
        return tomlString(list.join(QLatin1Char(' ')));
    QString out = QStringLiteral("\"\"\"\n");
    QString line;
    for (const QString &w : list) {
        if (!line.isEmpty() && line.size() + 1 + w.size() > 90) {
            out += line + QLatin1Char('\n');
            line.clear();
        }
        if (!line.isEmpty())
            line += QLatin1Char(' ');
        line += QString(w).replace(QLatin1Char('\\'), QStringLiteral("\\\\")).replace(QLatin1Char('"'), QStringLiteral("\\\""));
    }
    if (!line.isEmpty())
        out += line + QLatin1Char('\n');
    return out + QStringLiteral("\"\"\"");
}

struct KeywordClasses {
    QHash<QString, const El *> classes;

    void add(const El &root)
    {
        if (const El *kc = child(root, "keyword-classes"))
            for (const El &c : kc->children)
                if (c.name == QLatin1String("keyword-class"))
                    classes.insert(c.attr("name"), &c);
    }
    QString words(const QString &name, int depth = 0) const
    {
        const El *c = classes.value(name);
        if (!c || depth > 8)
            return {};
        QString out = c->text;
        for (const El &inc : c->children)
            if (inc.name == QLatin1String("include-class"))
                out += QLatin1Char(' ') + words(inc.attr("name"), depth + 1);
        return out.simplified();
    }
};

struct StyleDef {
    QString name;
    QString cls;
    QHash<QString, QString> attrs;   // PN's own colours: fore, back, bold, italic, underline, eolfilled
};

QColor pnColour(QString v)
{
    v = v.trimmed();
    if (v.startsWith(QLatin1Char('#')))
        v.remove(0, 1);
    if (v.startsWith(QLatin1String("0x"), Qt::CaseInsensitive))
        v.remove(0, 2);
    const QColor c(QLatin1Char('#') + v);
    return c.isValid() ? c : QColor();
}

// "{ fg = "#..", bold = true }" of PN's explicit style attributes; `night`
// adapts the colours for a dark background.
QString colourLine(const QHash<QString, QString> &a, bool night)
{
    QStringList parts;
    const QColor white(Qt::white), dark(0x1e, 0x1e, 0x1e);
    for (const auto &[attr, key, text] : {std::tuple{"fore", "fg", true}, std::tuple{"back", "bg", false}}) {
        QColor c = pnColour(a.value(QLatin1String(attr)));
        if (!c.isValid())
            continue;
        if (night)
            c = ColourPair::adapt(c, text, white, dark);
        parts << QStringLiteral("%1 = \"%2\"").arg(QLatin1String(key), c.name());
    }
    for (const auto &[attr, key] : {std::pair{"bold", "bold"}, std::pair{"italic", "italic"},
                                    std::pair{"underline", "underline"}, std::pair{"eolfilled", "eol_filled"}}) {
        const QString v = a.value(QLatin1String(attr)).toLower();
        if (v == QLatin1String("true") || v == QLatin1String("false"))
            parts << QStringLiteral("%1 = %2").arg(QLatin1String(key), v);
    }
    return parts.isEmpty() ? QString() : QStringLiteral("{ %1 }").arg(parts.join(QStringLiteral(", ")));
}

struct Language {
    QString lexer;
    QHash<QString, QString> comments;
    std::map<QString, QString> properties;
    std::map<int, QString> keywords;
    std::map<int, StyleDef> styles;
    QHash<QString, QString> attrs;   // folding flags etc.
};

void collectStyles(const El &parent, Language *lang)
{
    for (const El &s : parent.children) {
        if (s.name == QLatin1String("group")) {
            collectStyles(s, lang);
            continue;
        }
        if (s.name != QLatin1String("style"))
            continue;
        bool ok = false;
        const int key = s.attr("key").toInt(&ok);
        if (!ok)
            continue;
        QHash<QString, QString> own;
        for (const char *a : {"fore", "back", "bold", "italic", "underline", "eolfilled"})
            if (s.attrs.contains(QLatin1String(a)))
                own.insert(QLatin1String(a), s.attr(a));
        lang->styles[key] = {s.attr("name"), s.attr("class"), own};
    }
}

void merge(const El &el, const KeywordClasses &kw, Language *lang)
{
    for (auto it = el.attrs.cbegin(); it != el.attrs.cend(); ++it)
        lang->attrs.insert(it.key(), it.value());
    for (const El &c : el.children) {
        if (c.name == QLatin1String("lexer")) {
            lang->lexer = c.attr("name");
        } else if (c.name == QLatin1String("comments")) {
            lang->comments = c.attrs;
        } else if (c.name == QLatin1String("property")) {
            lang->properties[c.attr("name")] = c.attr("value");
        } else if (c.name == QLatin1String("use-keywords")) {
            for (const El &k : c.children) {
                bool ok = false;
                const int key = k.attr("key").toInt(&ok);
                if (!ok)
                    continue;
                const QString cls = k.attr("class");
                lang->keywords[key] = cls.isEmpty() ? k.text.simplified() : kw.words(cls);
            }
        } else if (c.name == QLatin1String("use-styles")) {
            collectStyles(c, lang);
        }
    }
}

QString fileNameFor(const QString &name)
{
    QString n = name.toLower();
    n.replace(QRegularExpression(QStringLiteral("[^a-z0-9_-]")), QStringLiteral("_"));
    return n;
}

} // namespace

QHash<QString, QStringList> parseExtMap(const QByteArray &data)
{
    QHash<QString, QStringList> map;
    for (const QByteArray &raw : data.split('\n')) {
        const QString line = QString::fromUtf8(raw).trimmed();
        const int eq = line.indexOf(QLatin1Char('='));
        if (line.isEmpty() || line.startsWith(QLatin1Char(';')) || line.startsWith(QLatin1Char('#')) || eq <= 0)
            continue;
        const QString what = line.left(eq).trimmed();
        const QString scheme = line.mid(eq + 1).trimmed().toLower();
        if (what.startsWith(QLatin1Char('.')))
            map[scheme] << what.mid(1).toLower();
        else
            map[scheme] << QLatin1Char('=') + what;   // a file name
    }
    return map;
}

QList<Converted> convert(const QByteArray &xml, const QByteArray &master, const QHash<QString, QStringList> &extMap,
                         QString *error)
{
    El doc;
    if (!readTree(xml, &doc, error))
        return {};
    const El *root = child(doc, "Scheme");
    if (!root) {
        *error = QStringLiteral("not a PN scheme file (no <Scheme> element)");
        return {};
    }
    El masterDoc;
    QString masterError;
    KeywordClasses kw;
    if (!master.isEmpty() && readTree(master, &masterDoc, &masterError))
        if (const El *m = child(masterDoc, "Scheme"))
            kw.add(*m);
    kw.add(*root);

    QHash<QString, const El *> bases;
    for (const El &c : root->children)
        if (c.name == QLatin1String("base-language"))
            bases.insert(c.attr("name"), &c);

    QList<Converted> out;
    for (const El &l : root->children) {
        if (l.name != QLatin1String("language"))
            continue;
        Converted conv;
        conv.name = l.attr("name");
        conv.title = l.attr("title").isEmpty() ? conv.name : l.attr("title");
        if (conv.name.isEmpty()) {
            continue;
        }
        Language lang;
        if (const QString base = l.attr("base"); !base.isEmpty()) {
            if (const El *b = bases.value(base))
                merge(*b, kw, &lang);
            else
                conv.warnings << QStringLiteral("base language \"%1\" not found").arg(base);
        }
        merge(l, kw, &lang);

        QString lexer = lang.lexer.isEmpty() ? QStringLiteral("null") : lang.lexer;
        if (lexer != QLatin1String("null")) {
            Scintilla::ILexer5 *lx = PnLexers::create(lexer.toUtf8().constData());
            if (!lx) {
                conv.warnings << QStringLiteral("Lexilla has no lexer \"%1\"; the scheme uses plain text").arg(lexer);
                lexer = QStringLiteral("null");
            } else {
                lx->Release();
            }
        }

        QStringList exts, names;
        for (const QString &e : extMap.value(conv.name.toLower())) {
            if (e.startsWith(QLatin1Char('=')))
                names << e.mid(1);
            else
                exts << e;
        }

        QString t;
        QTextStream s(&t);
        s << "# Converted from Programmer's Notepad's \"" << conv.title << "\" scheme (pnqt --import-scheme).\n"
          << "# Colours come from the theme; the [styles] below map PN's styles to roles,\n# [colours.*] keeps PN's own colours of this language.\n\n";
        s << "[scheme]\n";
        s << "name = " << tomlString(conv.name) << '\n';
        s << "title = " << tomlString(conv.title) << '\n';
        s << "lexer = " << tomlString(lexer) << '\n';
        auto list = [](const QStringList &items) {
            QStringList quoted;
            for (const QString &i : items)
                quoted << tomlString(i);
            return QLatin1Char('[') + quoted.join(QStringLiteral(", ")) + QLatin1Char(']');
        };
        s << "extensions = " << list(exts) << '\n';
        if (!names.isEmpty())
            s << "filenames = " << list(names) << '\n';
        if (const QString wc = lang.attrs.value(QStringLiteral("wordchars")); !wc.isEmpty())
            s << "wordchars = " << tomlString(wc) << '\n';
        if (exts.isEmpty() && names.isEmpty())
            conv.warnings << QStringLiteral("no file extensions known: add them to extensions = [...]");

        const QString line = lang.comments.value(QStringLiteral("line"));
        const QString start = lang.comments.value(QStringLiteral("streamStart"));
        const QString end = lang.comments.value(QStringLiteral("streamEnd"));
        if (!line.isEmpty() || (!start.isEmpty() && !end.isEmpty())) {
            s << "\n[comments]\n";
            if (!line.isEmpty())
                s << "line = " << tomlString(line) << '\n';
            if (!start.isEmpty() && !end.isEmpty())
                s << "block = [" << tomlString(start) << ", " << tomlString(end) << "]\n";
        }

        bool anyKeywords = false;
        for (const auto &[key, words] : lang.keywords)
            anyKeywords = anyKeywords || (!words.isEmpty() && key >= 0 && key <= 8);
        if (anyKeywords) {
            s << "\n[keywords]\n";
            for (const auto &[key, words] : lang.keywords)
                if (!words.isEmpty() && key >= 0 && key <= 8)
                    s << key << " = " << tomlWords(words) << '\n';
        }

        // Folding flags (PN language attributes) become Lexilla properties.
        std::map<QString, QString> props = lang.properties;
        const std::pair<const char *, const char *> flags[] = {{"folding", "fold"},
                                                               {"foldcomments", "fold.comment"},
                                                               {"foldcompact", "fold.compact"},
                                                               {"foldpreproc", "fold.preprocessor"},
                                                               {"foldelse", "fold.at.else"}};
        for (const auto &[attr, prop] : flags) {
            const QString v = lang.attrs.value(QString::fromLatin1(attr));
            if (!v.isEmpty() && !props.count(QString::fromLatin1(prop)))
                props[QString::fromLatin1(prop)] = v == QLatin1String("true") ? QStringLiteral("1") : QStringLiteral("0");
        }
        if (!props.empty()) {
            s << "\n[properties]\n";
            for (const auto &[k, v] : props)
                s << tomlKey(k) << " = " << tomlString(v) << '\n';
        }

        QStringList styleLines;
        QStringList unmapped;
        for (const auto &[key, def] : lang.styles) {
            if (key >= 32 && key <= 39)
                continue;   // Scintilla's predefined styles: from the theme
            QString role = roleForClass(def.cls);
            QString how = def.cls.isEmpty() ? QString() : QStringLiteral(" (class %1)").arg(def.cls);
            if (role.isEmpty()) {
                role = roleForName(def.name);
                how = QStringLiteral(" (from the name)");
            }
            if (role.isEmpty()) {
                unmapped << QStringLiteral("%1 \"%2\"").arg(key).arg(def.name);
                continue;
            }
            styleLines << QStringLiteral("%1 = %2   # %3%4").arg(key).arg(tomlString(role), def.name, how);
        }
        if (!styleLines.isEmpty()) {
            s << "\n[styles]\n";
            for (const QString &l2 : std::as_const(styleLines))
                s << l2 << '\n';
        }
        // PN's own colours of this language: light as PN had them, night
        // adjusted for a dark background (Fonts and Colours > Advanced).
        QStringList light, night;
        for (const auto &[key, def] : lang.styles) {
            if (key >= 32 && key <= 39)
                continue;
            const QString l = colourLine(def.attrs, false);
            if (l.isEmpty())
                continue;
            light << QStringLiteral("%1 = %2   # %3").arg(key).arg(l, def.name);
            night << QStringLiteral("%1 = %2").arg(key).arg(colourLine(def.attrs, true));
        }
        if (!light.isEmpty()) {
            s << "\n# PN's own colours for this language (night: adjusted from them). Delete to use the theme's.\n";
            s << "[colours.light]\n";
            for (const QString &l2 : std::as_const(light))
                s << l2 << '\n';
            s << "\n[colours.night]\n";
            for (const QString &l2 : std::as_const(night))
                s << l2 << '\n';
        }
        if (!unmapped.isEmpty())
            conv.warnings << QStringLiteral("styles without a role (the lexer's tags decide): %1")
                                 .arg(unmapped.join(QStringLiteral(", ")));
        s.flush();
        conv.toml = t.toUtf8();

        // Must load like any scheme.
        Scheme check;
        QString parseError;
        if (!Scheme::parse(conv.toml, conv.name, &check, &parseError))
            conv.warnings << QStringLiteral("the converted file does not parse: %1").arg(parseError);
        out << conv;
    }
    if (out.isEmpty() && error)
        *error = QStringLiteral("no <language> in the file");
    return out;
}

QList<Converted> convertFile(const QString &path, QString *error)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        *error = f.errorString();
        return {};
    }
    const QDir dir = QFileInfo(path).absoluteDir();
    QByteArray master;
    if (QFileInfo(path).fileName().compare(QLatin1String("master.scheme"), Qt::CaseInsensitive) != 0) {
        QFile m(dir.filePath(QStringLiteral("master.scheme")));
        if (m.open(QIODevice::ReadOnly))
            master = m.readAll();
    }
    QHash<QString, QStringList> extMap;
    QFile e(dir.filePath(QStringLiteral("extmap.dat")));
    if (e.open(QIODevice::ReadOnly))
        extMap = parseExtMap(e.readAll());
    // Languages extmap.dat does not know: the built-in scheme's extensions.
    for (const Scheme *s : SchemeRegistry::instance().schemes())
        if (!extMap.contains(s->name)) {
            QStringList list = s->extensions;
            for (const QString &n : s->filenames)
                list << QLatin1Char('=') + n;
            extMap.insert(s->name, list);
        }
    return convert(f.readAll(), master, extMap, error);
}

int run(const QStringList &files, const QString &outputDir, bool force)
{
    QTextStream out(stdout);
    QTextStream err(stderr);
    const QString dir = outputDir.isEmpty() ? Settings::userSchemesDir() : outputDir;
    if (!QDir().mkpath(dir)) {
        err << "Cannot create " << QDir::toNativeSeparators(dir) << '\n';
        return 1;
    }
    int failures = 0;
    for (const QString &file : files) {
        if (QFileInfo(file).fileName().compare(QLatin1String("master.scheme"), Qt::CaseInsensitive) == 0) {
            out << QDir::toNativeSeparators(file) << ": shared definitions only (read for the other files)\n";
            continue;
        }
        QString error;
        const QList<Converted> list = convertFile(file, &error);
        if (list.isEmpty()) {
            err << QDir::toNativeSeparators(file) << ": " << error << '\n';
            ++failures;
            continue;
        }
        for (const Converted &c : list) {
            const QString target = QDir(dir).filePath(fileNameFor(c.name) + QStringLiteral(".toml"));
            if (QFileInfo::exists(target) && !force) {
                out << c.title << ": skipped, " << QDir::toNativeSeparators(target)
                    << " exists (--force overwrites)\n";
                continue;
            }
            QSaveFile f(target);
            if (!f.open(QIODevice::WriteOnly) || f.write(c.toml) != c.toml.size() || !f.commit()) {
                err << QDir::toNativeSeparators(target) << ": " << f.errorString() << '\n';
                ++failures;
                continue;
            }
            out << c.title << " -> " << QDir::toNativeSeparators(target) << '\n';
            for (const QString &w : c.warnings)
                out << "  note: " << w << '\n';
        }
    }
    return failures ? 1 : 0;
}

} // namespace PnSchemeImport
