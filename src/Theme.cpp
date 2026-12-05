/*
 * This file is part of Notepad Next.
 * Copyright 2026 Justin Dailey
 *
 * Notepad Next is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Notepad Next is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Notepad Next.  If not, see <https://www.gnu.org/licenses/>.
 */


#include "Theme.h"

#include <QFile>
#include <QFileInfo>
#include <QXmlStreamReader>


static std::optional<int> readInt(const QXmlStreamAttributes &attrs, QLatin1String name, int base = 10)
{
    bool ok = false;
    const int i = attrs.value(name).toInt(&ok, base);
    return ok ? std::optional<int>(i) : std::nullopt;
}

// Notepad++ stores colours as RRGGBB hex strings, scintilla uses BGR
static std::optional<int> readColour(const QXmlStreamAttributes &attrs, QLatin1String name)
{
    const std::optional<int> rgb = readInt(attrs, name, 16);
    if (!rgb) {
        return std::nullopt;
    }

    return ((*rgb & 0xFF) << 16) | (*rgb & 0xFF00) | ((*rgb >> 16) & 0xFF);
}

static ThemeStyle readStyle(const QXmlStreamAttributes &attrs)
{
    ThemeStyle style;
    style.fore = readColour(attrs, QLatin1String("fgColor"));
    style.back = readColour(attrs, QLatin1String("bgColor"));
    style.fontStyle = readInt(attrs, QLatin1String("fontStyle"));
    return style;
}

// Notepad++ names a few lexers differently than the language definitions do
static QString normalizeLexerName(const QString &name)
{
    const QString lower = name.toLower();

    if (lower == QStringLiteral("javascript.js")) {
        return QStringLiteral("javascript");
    }

    return lower;
}


QString Theme::defaultThemeName()
{
    return QStringLiteral("Default");
}

bool Theme::loadFromFile(const QString &filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        qWarning("Unable to open theme file \"%s\"", qUtf8Printable(filePath));
        return false;
    }

    QXmlStreamReader xml(&file);
    QString currentLexer;

    globalStyles.clear();
    lexerStyles.clear();

    while (!xml.atEnd()) {
        xml.readNext();

        if (xml.isStartElement()) {
            const QXmlStreamAttributes attrs = xml.attributes();

            if (xml.name() == QLatin1String("LexerType")) {
                currentLexer = normalizeLexerName(attrs.value(QLatin1String("name")).toString());
            }
            else if (xml.name() == QLatin1String("WordsStyle") && !currentLexer.isEmpty()) {
                const std::optional<int> styleId = readInt(attrs, QLatin1String("styleID"));
                if (styleId) {
                    lexerStyles[currentLexer].insert(*styleId, readStyle(attrs));
                }
            }
            else if (xml.name() == QLatin1String("WidgetStyle")) {
                globalStyles.insert(attrs.value(QLatin1String("name")).toString(), readStyle(attrs));
            }
        }
        else if (xml.isEndElement() && xml.name() == QLatin1String("LexerType")) {
            currentLexer.clear();
        }
    }

    if (xml.hasError()) {
        qWarning("Error reading theme file \"%s\": %s", qUtf8Printable(filePath), qUtf8Printable(xml.errorString()));
        globalStyles.clear();
        lexerStyles.clear();
        return false;
    }

    themeName = QFileInfo(filePath).completeBaseName();

    return true;
}

std::optional<ThemeStyle> Theme::globalStyle(const QString &name) const
{
    auto it = globalStyles.constFind(name);
    if (it == globalStyles.constEnd()) {
        return std::nullopt;
    }

    return it.value();
}

QHash<int, ThemeStyle> Theme::stylesForLexer(const QString &lexerName) const
{
    return lexerStyles.value(lexerName.toLower());
}
