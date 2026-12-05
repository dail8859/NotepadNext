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


#ifndef THEME_H
#define THEME_H

#include <optional>

#include <QHash>
#include <QString>


// A style from a theme. Anything the theme doesn't specify is left alone
struct ThemeStyle
{
    std::optional<int> fore;
    std::optional<int> back;
    std::optional<int> fontStyle; // 1 = bold, 2 = italic, 4 = underline
};


// Themes are read from XML files using the same format
// as notepad++ themes (stylers.xml), so existing notepad++ themes can be used as is
class Theme
{
public:
    // The built-in theme, it has no file and doesn't change any colours
    static QString defaultThemeName();

    bool loadFromFile(const QString &filePath);

    QString name() const { return themeName; }
    bool isEmpty() const { return globalStyles.isEmpty() && lexerStyles.isEmpty(); }

    // Global styles are identified by their notepad++ name
    std::optional<ThemeStyle> globalStyle(const QString &name) const;

    // Language specific styles, keyed by scintilla style number
    QHash<int, ThemeStyle> stylesForLexer(const QString &lexerName) const;

private:
    QString themeName;
    QHash<QString, ThemeStyle> globalStyles;
    QHash<QString, QHash<int, ThemeStyle>> lexerStyles;
};

#endif // THEME_H
