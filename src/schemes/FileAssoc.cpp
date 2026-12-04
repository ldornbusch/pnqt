#include "schemes/FileAssoc.h"

#include "settings/Settings.h"

#include <QFileInfo>
#include <QRegularExpression>
#include <QSettings>

namespace FileAssoc {

namespace {

QList<Pair> read(const QString &group, const QList<Pair> &defaults)
{
    QSettings &ini = Settings::ini();
    if (!ini.childGroups().contains(group))
        return defaults;
    QList<Pair> out;
    const int n = ini.beginReadArray(group);
    for (int i = 0; i < n; ++i) {
        ini.setArrayIndex(i);
        out.append({ini.value(QStringLiteral("a")).toString(), ini.value(QStringLiteral("b")).toString()});
    }
    ini.endArray();
    return out;
}

void write(const QString &group, const QList<Pair> &list)
{
    QSettings &ini = Settings::ini();
    ini.remove(group);
    ini.beginWriteArray(group, int(list.size()));
    for (int i = 0; i < list.size(); ++i) {
        ini.setArrayIndex(i);
        ini.setValue(QStringLiteral("a"), list[i].first);
        ini.setValue(QStringLiteral("b"), list[i].second);
    }
    ini.endArray();
    ini.sync();
}

QStringList splitExts(const QString &s)
{
    QStringList out;
    for (QString e : s.split(QLatin1Char(';'), Qt::SkipEmptyParts)) {
        e = e.trimmed();
        while (e.startsWith(QLatin1Char('.')) || e.startsWith(QLatin1Char('*')))
            e.remove(0, 1);
        if (!e.isEmpty())
            out << e.toLower();
    }
    return out;
}

} // namespace

QList<Pair> fileTypes() { return read(QStringLiteral("fileTypes"), {}); }
void setFileTypes(const QList<Pair> &list) { write(QStringLiteral("fileTypes"), list); }

QString schemeForFile(const QString &path)
{
    const QString name = QFileInfo(path).fileName();
    QString best;
    int bestLen = -1;
    for (const Pair &p : fileTypes()) {
        const QString m = p.first.trimmed();
        if (m.isEmpty() || p.second.isEmpty())
            continue;
        bool hit = false;
        if (m.contains(QLatin1Char('*')) || m.contains(QLatin1Char('?'))) {
            hit = QRegularExpression(QRegularExpression::wildcardToRegularExpression(m),
                                     QRegularExpression::CaseInsensitiveOption)
                      .match(name)
                      .hasMatch();
        } else if (m.startsWith(QLatin1Char('.'))) {
            hit = name.endsWith(m, Qt::CaseInsensitive);
        } else {
            // A bare word: a file name, else an extension.
            hit = name.compare(m, Qt::CaseInsensitive) == 0 || name.endsWith(QLatin1Char('.') + m, Qt::CaseInsensitive);
        }
        if (hit && m.size() > bestLen) {
            best = p.second;
            bestLen = int(m.size());
        }
    }
    return best;
}

QList<Pair> defaultSmartStart()
{
    // PN's defaults (smartstart.cpp), with PN-Qt's scheme names, plus shebangs.
    return {{QStringLiteral("#ifndef"), QStringLiteral("cpp")},
            {QStringLiteral("#include"), QStringLiteral("cpp")},
            {QStringLiteral("/*"), QStringLiteral("cpp")},
            {QStringLiteral("unit"), QStringLiteral("pascal")},
            {QStringLiteral("public class"), QStringLiteral("csharp")},
            {QStringLiteral("<?php"), QStringLiteral("php")},
            {QStringLiteral("<?xml"), QStringLiteral("xml")},
            {QStringLiteral("<html"), QStringLiteral("html")},
            {QStringLiteral("<!DOCTYPE html"), QStringLiteral("html")},
            {QStringLiteral("<!--"), QStringLiteral("xml")},
            {QStringLiteral("import"), QStringLiteral("python")},
            {QStringLiteral("#!/usr/bin/perl"), QStringLiteral("perl")},
            {QStringLiteral("#!/usr/local/bin/perl"), QStringLiteral("perl")},
            {QStringLiteral("#!/usr/bin/env python"), QStringLiteral("python")},
            {QStringLiteral("#!/usr/bin/python"), QStringLiteral("python")},
            {QStringLiteral("#!/bin/sh"), QStringLiteral("bash")},
            {QStringLiteral("#!/bin/bash"), QStringLiteral("bash")},
            {QStringLiteral("#!/usr/bin/env bash"), QStringLiteral("bash")},
            {QStringLiteral("#!/usr/bin/env ruby"), QStringLiteral("ruby")},
            {QStringLiteral("#!/usr/bin/env node"), QStringLiteral("javascript")},
            {QStringLiteral("#!/usr/bin/env lua"), QStringLiteral("lua")}};
}

QList<Pair> smartStart() { return read(QStringLiteral("smartStart"), defaultSmartStart()); }
void setSmartStart(const QList<Pair> &list) { write(QStringLiteral("smartStart"), list); }

QString smartStartScheme(const QByteArray &start)
{
    QString best;
    qsizetype bestLen = 0;
    for (const Pair &p : smartStart()) {
        const QByteArray phrase = p.first.toUtf8();
        if (!phrase.isEmpty() && phrase.size() > bestLen && start.startsWith(phrase)) {
            best = p.second;
            bestLen = phrase.size();
        }
    }
    return best;
}

int smartStartLongest()
{
    int n = 0;
    for (const Pair &p : smartStart())
        n = qMax(n, int(p.first.toUtf8().size()));
    return n;
}

QList<Pair> defaultAlternates()
{
    // PN's defaults (afiles.cpp), with more C/C++ and Objective-C extensions.
    return {{QStringLiteral(".cxx;.c;.cpp;.cc;.c++;.m;.mm"), QStringLiteral(".h;.hpp;.hh;.hxx;.h++;.inl")},
            {QStringLiteral(".dfm"), QStringLiteral(".pas")},
            {QStringLiteral(".d"), QStringLiteral(".di")}};
}

QList<Pair> alternates() { return read(QStringLiteral("alternateFiles"), defaultAlternates()); }
void setAlternates(const QList<Pair> &list) { write(QStringLiteral("alternateFiles"), list); }

QStringList alternateExtensions(const QString &suffix)
{
    const QString ext = suffix.toLower();
    QStringList out;
    for (const Pair &p : alternates()) {
        const QStringList a = splitExts(p.first), b = splitExts(p.second);
        if (a.contains(ext))
            out << b;
        if (b.contains(ext))
            out << a;
    }
    out.removeDuplicates();
    return out;
}

} // namespace FileAssoc
