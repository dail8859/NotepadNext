/*
 * This file is part of Notepad Next.
 * Copyright 2021 Justin Dailey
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


#ifndef EDITORMANAGER_H
#define EDITORMANAGER_H

#include <QObject>
#include <QPointer>
#include <QStringList>

#include "Theme.h"


class ApplicationSettings;
class ScintillaNext;

class EditorManager : public QObject
{
    Q_OBJECT

public:
    explicit EditorManager(ApplicationSettings *settings, QObject *parent = nullptr);

    ScintillaNext *createEditor(const QString &name);
    ScintillaNext *createEditorFromFile(const QString &filePath, bool tryToCreate=false);

    ScintillaNext *getEditorByFilePath(const QString &filePath);

    void manageEditor(ScintillaNext *editor);

    QList<QPointer<ScintillaNext>> getEditors();

    // The default theme is always first
    QStringList availableThemes() const;

    QString userThemesDirectory() const;

    // Needs called any time the language styles have been (re)applied
    void applyThemeToLanguageStyles(ScintillaNext *editor, const QStringList &lexerNames) const;

signals:
    void editorCreated(ScintillaNext *editor);
    void editorClosed(ScintillaNext *editor);

    // The language styles of each editor need reapplied after this since they get reset
    void themeChanged();

private:
    void setupEditor(ScintillaNext *editor);
    void purgeOldEditorPointers();
    int detectEOLMode(ScintillaNext *editor) const;

    QHash<QString, QString> themeFiles() const;
    void loadTheme(const QString &themeName);
    void applyEditorColors(ScintillaNext *editor) const;

    QList<QPointer<ScintillaNext>> editors;
    ApplicationSettings *settings;
    Theme theme;
};

#endif // EDITORMANAGER_H
