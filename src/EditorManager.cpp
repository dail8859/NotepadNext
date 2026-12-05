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

#include <QApplication>
#include <QDir>
#include <QFileInfo>

#include "ApplicationSettings.h"

#include "EditorManager.h"
#include "ScintillaNext.h"
#include "Scintilla.h"

// Editor decorators
#include "BraceMatch.h"
#include "HighlightedScrollBar.h"
#include "SmartHighlighter.h"
#include "SurroundSelection.h"
#include "LineNumbers.h"
#include "BetterMultiSelection.h"
#include "AutoIndentation.h"
#include "AutoCompletion.h"
#include "URLFinder.h"
#include "BookMarkDecorator.h"
#include "HTMLAutoCompleteDecorator.h"


const int MARK_HIDELINESBEGIN = 23;
const int MARK_HIDELINESEND = 22;
const int MARK_HIDELINESUNDERLINE = 21;


EditorManager::EditorManager(ApplicationSettings *settings, QObject *parent)
    : QObject(parent), settings(settings)
{
    loadTheme(settings->editorTheme());

    connect(settings, &ApplicationSettings::editorThemeChanged, this, [=, this](QString themeName) {
        loadTheme(themeName);

        for (auto &editor : getEditors()) {
            applyEditorColors(editor);
        }

        emit themeChanged();
    });

    connect(this, &EditorManager::editorCreated, this, [=, this](ScintillaNext *editor) {
        connect(editor, &ScintillaNext::closed, this, [=, this]() {
            emit editorClosed(editor);
        });
    });

    connect(settings, &ApplicationSettings::showWrapSymbolChanged, this, [=, this](bool b) {
        for (auto &editor : getEditors()) {
            editor->setWrapVisualFlags(b ? SC_WRAPVISUALFLAG_END : SC_WRAPVISUALFLAG_NONE);
        }
    });


    connect(settings, &ApplicationSettings::showWhitespaceChanged, this, [=, this](bool b) {
        // TODO: could make SCWS_VISIBLEALWAYS configurable via settings. Probably not worth
        // taking up menu space e.g. show all, show leading, show trailing
        for (auto &editor : getEditors()) {
            editor->setViewWS(b ? SCWS_VISIBLEALWAYS : SCWS_INVISIBLE);
        }
    });

    connect(settings, &ApplicationSettings::showEndOfLineChanged, this, [=, this](bool b) {
        for (auto &editor : getEditors()) {
            editor->setViewEOL(b);
        }
    });

    connect(settings, &ApplicationSettings::showIndentGuideChanged, this, [=, this](bool b) {
        for (auto &editor : getEditors()) {
            editor->setIndentationGuides(b ? SC_IV_LOOKBOTH : SC_IV_NONE);
        }
    });

    connect(settings, &ApplicationSettings::wordWrapChanged, this, [=, this](bool b) {
        if (b) {
            for (auto &editor : getEditors()) {
                editor->setWrapMode(SC_WRAP_WORD);
            }
        }
        else {
            for (auto &editor : getEditors()) {
                // Store the top line and restore it after the lines have been unwrapped
                int topLine = editor->docLineFromVisible(editor->firstVisibleLine());
                editor->setWrapMode(SC_WRAP_NONE);
                editor->setFirstVisibleLine(topLine);
            }
        }
    });

    connect(settings, &ApplicationSettings::fontNameChanged, this, [=, this](QString fontName){
        for (auto &editor : getEditors()) {
            for (int i = 0; i <= STYLE_MAX; ++i) {
                editor->styleSetFont(i, fontName.toUtf8().data());
            }
        }
    });

    connect(settings, &ApplicationSettings::fontSizeChanged, this, [=, this](int fontSize){
        for (auto &editor : getEditors()) {
            for (int i = 0; i <= STYLE_MAX; ++i) {
                editor->styleSetSize(i, fontSize);
            }
        }
    });

    connect(settings, &ApplicationSettings::urlHighlightingChanged, this, [=, this](bool b){
        for (auto &editor : getEditors()) {
            URLFinder *decorator = editor->findChild<URLFinder *>(QString(), Qt::FindDirectChildrenOnly);
            if (decorator) {
                decorator->setEnabled(b);
            }
        }
    });

    connect(settings, &ApplicationSettings::showLineNumbersChanged, this, [=, this](bool b){
        for (auto &editor : getEditors()) {
            LineNumbers *decorator = editor->findChild<LineNumbers *>(QString(), Qt::FindDirectChildrenOnly);
            if (decorator) {
                decorator->setEnabled(b);
            }
        }
    });

    connect(settings, &ApplicationSettings::autoCompletionChanged, this, [=, this](bool b){
        for (auto &editor : getEditors()) {
            AutoCompletion *decorator = editor->findChild<AutoCompletion *>(QString(), Qt::FindDirectChildrenOnly);
            if (decorator) {
                decorator->setEnabled(b);
                if (!b && editor->autoCActive())
                    editor->autoCCancel();
            }
        }
    });
}

ScintillaNext *EditorManager::createEditor(const QString &name)
{
    ScintillaNext *editor = new ScintillaNext(name);

    manageEditor(editor);

    return editor;
}

ScintillaNext *EditorManager::createEditorFromFile(const QString &filePath, bool tryToCreate)
{
    ScintillaNext *editor = ScintillaNext::fromFile(filePath, tryToCreate);

    if (editor) {
        manageEditor(editor);
    }

    return editor;
}

ScintillaNext *EditorManager::getEditorByFilePath(const QString &filePath)
{
    QFileInfo newInfo(filePath);
    newInfo.makeAbsolute();

    purgeOldEditorPointers();

    for (ScintillaNext *editor : qAsConst(editors)) {
        if (editor->isFile() && editor->getFileInfo() == newInfo) {
            return editor;
        }
    }

    return Q_NULLPTR;
}

void EditorManager::manageEditor(ScintillaNext *editor)
{
    editors.append(QPointer<ScintillaNext>(editor));

    setupEditor(editor);

    emit editorCreated(editor);
}

#ifdef Q_OS_MACOS
// Scintilla's macOS key bindings are gated on PLAT_GTK_MACOSX (see KeyMap.cxx), which is
// never defined for the Qt platform layer, so they never take effect. Scintilla also routes
// word-wise movement through SCI_META, a modifier that the Qt layer does not report at all.
// The bindings are assigned here rather than by patching the bundled Scintilla so that
// updating Scintilla cannot silently revert them.
//
// On macOS Qt reports Command as Qt::ControlModifier (i.e. SCMOD_CTRL) and Option as
// Qt::AltModifier (SCMOD_ALT).
static void setupMacOsKeys(ScintillaNext *editor)
{
    constexpr int Cmd = SCMOD_CTRL;
    constexpr int Opt = SCMOD_ALT;
    constexpr int Shift = SCMOD_SHIFT;

    struct KeyBinding {
        int key;
        int modifiers;
        int message;
    };

    constexpr KeyBinding bindings[] = {
        // Command + arrow keys move to the start/end of the line and of the document
        {SCK_LEFT,  Cmd,               SCI_VCHOME},
        {SCK_LEFT,  Cmd | Shift,       SCI_VCHOMEEXTEND},
        {SCK_RIGHT, Cmd,               SCI_LINEEND},
        {SCK_RIGHT, Cmd | Shift,       SCI_LINEENDEXTEND},
        {SCK_UP,    Cmd,               SCI_DOCUMENTSTART},
        {SCK_DOWN,  Cmd,               SCI_DOCUMENTEND},

        // Command + Shift + Up/Down are deliberately left alone. They are already used by
        // the Move Selected Lines Up/Down actions, and those actions receive the key press
        // before the editor does.

        // Option + arrow keys move by word
        {SCK_LEFT,  Opt,               SCI_WORDLEFT},
        {SCK_LEFT,  Opt | Shift,       SCI_WORDLEFTEXTEND},
        {SCK_RIGHT, Opt,               SCI_WORDRIGHT},
        {SCK_RIGHT, Opt | Shift,       SCI_WORDRIGHTEXTEND},

        // Option + Shift + Left/Right now select by word, so add Command + Option + Shift +
        // arrow keys for rectangular selection. Option + Shift + Up/Down are left with
        // Scintilla's default rectangular behaviour since nothing else uses them.
        {SCK_LEFT,  Cmd | Opt | Shift, SCI_CHARLEFTRECTEXTEND},
        {SCK_RIGHT, Cmd | Opt | Shift, SCI_CHARRIGHTRECTEXTEND},
        {SCK_UP,    Cmd | Opt | Shift, SCI_LINEUPRECTEXTEND},
        {SCK_DOWN,  Cmd | Opt | Shift, SCI_LINEDOWNRECTEXTEND},

        // Deleting by word/to the start of the line, and redo
        {SCK_BACK,  Opt,               SCI_DELWORDLEFT},
        {SCK_BACK,  Cmd,               SCI_DELLINELEFT},
        {'Z',       Cmd | Shift,       SCI_REDO},
    };

    for (const KeyBinding &binding : bindings) {
        editor->assignCmdKey(binding.key + (binding.modifiers << 16), binding.message);
    }
}
#endif

void EditorManager::setupEditor(ScintillaNext *editor)
{
    qInfo(Q_FUNC_INFO);

    editor->clearCmdKey(SCK_INSERT);

#ifdef Q_OS_MACOS
    setupMacOsKeys(editor);
#endif

    editor->setFoldMarkers(QStringLiteral("box"));

    editor->setScaleTechnique(SCALE_TECHNIQUE_PIXEL_ALIGNED);

    editor->setIdleStyling(SC_IDLESTYLING_TOVISIBLE);
    editor->setEndAtLastLine(false);

    editor->setMultipleSelection(true);
    editor->setAdditionalSelectionTyping(true);
    editor->setMultiPaste(SC_MULTIPASTE_EACH);
    editor->setVirtualSpaceOptions(SCVS_RECTANGULARSELECTION);

    editor->setMarginLeft(2);

    editor->setMarginWidthN(0, 30);
    editor->setMarginMaskN(1, (1<<MARK_HIDELINESBEGIN) | (1<<MARK_HIDELINESEND) | (1<<MARK_HIDELINESUNDERLINE));
    editor->setMarginMaskN(2, SC_MASK_FOLDERS);
    editor->setMarginWidthN(2, 14);

    editor->markerDefine(MARK_HIDELINESUNDERLINE, SC_MARK_UNDERLINE);
    editor->markerSetBack(MARK_HIDELINESUNDERLINE, 0x77CC77);

    editor->markerDefine(MARK_HIDELINESBEGIN, SC_MARK_ARROW);
    editor->markerDefine(MARK_HIDELINESEND, SC_MARK_ARROWDOWN);

    editor->setMarginSensitiveN(2, true);

    editor->setFoldFlags(SC_FOLDFLAG_LINEAFTER_CONTRACTED);
    editor->setScrollWidthTracking(true);
    editor->setScrollWidth(1);

    editor->setTabDrawMode(SCTD_STRIKEOUT);
    editor->setTabWidth(4);
    editor->setBackSpaceUnIndents(true);

    editor->setCaretLineVisible(true);
    editor->setCaretLineVisibleAlways(true);
    editor->setCaretWidth(2);

    editor->setWhitespaceSize(2);

    editor->setAutomaticFold(SC_AUTOMATICFOLD_SHOW | SC_AUTOMATICFOLD_CLICK | SC_AUTOMATICFOLD_CHANGE);
    editor->markerEnableHighlight(true);

    editor->setCharsDefault();
    editor->setWordChars(editor->wordChars() + settings->additionalWordChars().toLatin1());

    applyEditorColors(editor);

    editor->setViewWS(settings->showWhitespace() ? SCWS_VISIBLEALWAYS : SCWS_INVISIBLE);
    editor->setViewEOL(settings->showEndOfLine());
    editor->setWrapVisualFlags(settings->showWrapSymbol() ? SC_WRAPVISUALFLAG_END : SC_WRAPVISUALFLAG_NONE);
    editor->setIndentationGuides(settings->showIndentGuide() ? SC_IV_LOOKBOTH : SC_IV_NONE);
    editor->setWrapMode(settings->wordWrap() ? SC_WRAP_WORD : SC_WRAP_NONE);

    int detectedEOLMode = detectEOLMode(editor);
    if (detectedEOLMode == -1) {
        if (!settings->defaultEOLMode().isEmpty()) {
            const int eol = ScintillaNext::stringToEolMode(settings->defaultEOLMode().toLower());

            if (eol != -1)
                editor->setEOLMode(eol);
            else
                qWarning("Unexpected DefaultEOLMode: %s", qUtf8Printable(settings->defaultEOLMode()));
        }
        // else it will just stay whatever EOL mode it was when it was created
    }
    else {
        editor->setEOLMode(detectedEOLMode);
    }

    // Decorators
    SmartHighlighter *s = new SmartHighlighter(editor);
    s->setEnabled(true);

    HighlightedScrollBarDecorator *h = new HighlightedScrollBarDecorator(editor);
    h->setEnabled(true);

    BraceMatch *b = new BraceMatch(editor);
    b->setEnabled(true);

    LineNumbers *l = new LineNumbers(editor);
    l->setEnabled(settings->showLineNumbers());

    SurroundSelection *ss = new SurroundSelection(editor);
    ss->setEnabled(true);

    BetterMultiSelection *bms = new BetterMultiSelection(editor);
    bms->setEnabled(true);

    AutoIndentation *ai = new AutoIndentation(editor);
    ai->setEnabled(true);

    AutoCompletion *ac = new AutoCompletion(editor);
    ac->setEnabled(settings->autoCompletion());

    URLFinder *uf = new URLFinder(editor);
    uf->setEnabled(settings->urlHighlighting());

    BookMarkDecorator *bm = new BookMarkDecorator(editor);
    bm->setEnabled(true);

    new HTMLAutoCompleteDecorator(editor);
}

void EditorManager::purgeOldEditorPointers()
{
    QMutableListIterator<QPointer<ScintillaNext>> it(editors);

    while (it.hasNext()) {
        QPointer<ScintillaNext> pointer = it.next();
        if (pointer.isNull())
            it.remove();
    }
}

QList<QPointer<ScintillaNext> > EditorManager::getEditors()
{
    purgeOldEditorPointers();
    return editors;
}

int EditorManager::detectEOLMode(ScintillaNext *editor) const
{
    qInfo(Q_FUNC_INFO);

    const int MIN_LINE_THRESHOLD = 3;
    const int MAX_BYTES_TO_CHECK = 10*1024;

    int index = 0;
    int lf = 0;
    int cr = 0;
    int crlf = 0;
    int chPrev = ' ';
    int chNext = editor->charAt(index);

    for (int i = 0; i < qMin(MAX_BYTES_TO_CHECK, (int) editor->length()); ++i) {
        int ch = chNext;
        chNext = editor->charAt(i + 1);

        if (ch == '\r') {
            if (chNext == '\n') crlf++;
            else cr++;
        }
        else if (ch == '\n') {
            if (chPrev != '\r') lf++;
        }

        chPrev = ch;

        // If any meet some minimum threshold then just declare victory
        if (crlf == MIN_LINE_THRESHOLD) return SC_EOL_CRLF;
        else if (cr == MIN_LINE_THRESHOLD) return SC_EOL_CR;
        else if (lf == MIN_LINE_THRESHOLD) return SC_EOL_LF;
    }

    // There are either no lines or only a few, so make a best effort determination

    if (crlf > cr && crlf > lf) {
        return SC_EOL_CRLF;
    }
    else if (cr > lf) {
        return SC_EOL_CR;
    }
    else if (lf > cr) {
        return SC_EOL_LF;
    }
    else {
        return -1;
    }
}

QHash<QString, QString> EditorManager::themeFiles() const
{
    QHash<QString, QString> files;

    // User themes are loaded last so they can replace a built-in theme with the same name
    const QStringList directories = {QStringLiteral(":/themes"), userThemesDirectory()};

    for (const QString &directory : directories) {
        const QFileInfoList fileInfos = QDir(directory).entryInfoList({QStringLiteral("*.xml")}, QDir::Files);

        for (const QFileInfo &fileInfo : fileInfos) {
            files.insert(fileInfo.completeBaseName(), fileInfo.absoluteFilePath());
        }
    }

    // Default is built in and can't be replaced
    files.remove(Theme::defaultThemeName());

    return files;
}

QStringList EditorManager::availableThemes() const
{
    QStringList names = themeFiles().keys();
    names.sort(Qt::CaseInsensitive);
    names.prepend(Theme::defaultThemeName());

    return names;
}

QString EditorManager::userThemesDirectory() const
{
    // Keep themes next to the settings file so this also works for portable installs
    return QFileInfo(settings->fileName()).absoluteDir().filePath(QStringLiteral("themes"));
}

void EditorManager::loadTheme(const QString &themeName)
{
    qInfo("Loading theme: \"%s\"", qUtf8Printable(themeName));

    theme = Theme();

    if (themeName == Theme::defaultThemeName()) {
        return;
    }

    const QString filePath = themeFiles().value(themeName);

    if (filePath.isEmpty()) {
        qWarning("Theme \"%s\" not found, using the default theme", qUtf8Printable(themeName));
    }
    else if (!theme.loadFromFile(filePath)) {
        theme = Theme();
    }
}

// Sets all the colours that aren't part of a language. Anything the theme doesn't specify uses the built-in colours
void EditorManager::applyEditorColors(ScintillaNext *editor) const
{
    // Fall back to the built-in colour if the theme doesn't have one
    auto themeFore = [this](const QString &name, int fallback) {
        const std::optional<ThemeStyle> style = theme.globalStyle(name);
        return (style && style->fore) ? *style->fore : fallback;
    };
    auto themeBack = [this](const QString &name, int fallback) {
        const std::optional<ThemeStyle> style = theme.globalStyle(name);
        return (style && style->back) ? *style->back : fallback;
    };
    auto setStyleColours = [&](int style, const QString &name, int fore, int back) {
        editor->styleSetFore(style, themeFore(name, fore));
        editor->styleSetBack(style, themeBack(name, back));
    };

    // -1 means use Scintilla's own colour
    auto setElementColour = [&](int element, int colour) {
        if (colour == -1) {
            editor->resetElementColour(element);
        }
        else {
            editor->setElementColour(element, static_cast<sptr_t>(0xFF000000u | static_cast<unsigned int>(colour)));
        }
    };

    setStyleColours(STYLE_DEFAULT, QStringLiteral("Default Style"), 0x000000, 0xFFFFFF);
    editor->styleSetSize(STYLE_DEFAULT, settings->fontSize());
    editor->styleSetFont(STYLE_DEFAULT, settings->fontName().toUtf8().data());
    editor->styleClearAll();

    const int defaultBack = editor->styleBack(STYLE_DEFAULT);

    setStyleColours(STYLE_LINENUMBER, QStringLiteral("Line number margin"), 0x808080, 0xE4E4E4);
    editor->styleSetBold(STYLE_LINENUMBER, false);

    setStyleColours(STYLE_BRACELIGHT, QStringLiteral("Brace highlight style"), 0x0000FF, defaultBack);
    setStyleColours(STYLE_BRACEBAD, QStringLiteral("Bad brace colour"), 0x000080, defaultBack);
    setStyleColours(STYLE_INDENTGUIDE, QStringLiteral("Indent guideline style"), 0xC0C0C0, defaultBack);

    // STYLE_CONTROLCHAR
    // STYLE_CALLTIP
    // STYLE_FOLDDISPLAYTEXT

    editor->setEdgeColour(themeFore(QStringLiteral("Edge colour"), 0x80FFFF));

    // https://www.scintilla.org/ScintillaDoc.html#ElementColours
    // SC_ELEMENT_SELECTION_TEXT
    // SC_ELEMENT_SELECTION_ADDITIONAL_TEXT
    // SC_ELEMENT_SELECTION_ADDITIONAL_BACK
    // SC_ELEMENT_SELECTION_SECONDARY_TEXT
    // SC_ELEMENT_SELECTION_SECONDARY_BACK
    // SC_ELEMENT_SELECTION_INACTIVE_TEXT
    setElementColour(SC_ELEMENT_SELECTION_BACK, themeBack(QStringLiteral("Selected text colour"), -1));
    setElementColour(SC_ELEMENT_SELECTION_INACTIVE_BACK, themeBack(QStringLiteral("Selected text colour"), 0xE0E0E0));
    setElementColour(SC_ELEMENT_CARET, themeFore(QStringLiteral("Caret colour"), -1));
    // SC_ELEMENT_CARET_ADDITIONAL
    setElementColour(SC_ELEMENT_CARET_LINE_BACK, themeBack(QStringLiteral("Current line background colour"), 0xFFE8E8));
    setElementColour(SC_ELEMENT_WHITE_SPACE, themeFore(QStringLiteral("White space symbol"), 0xD0D0D0));
    // SC_ELEMENT_WHITE_SPACE_BACK
    // SC_ELEMENT_HOT_SPOT_ACTIVE
    // SC_ELEMENT_HOT_SPOT_ACTIVE_BACK
    setElementColour(SC_ELEMENT_FOLD_LINE, 0xA0A0A0);
    // SC_ELEMENT_HIDDEN_LINE

    // NOTE: Notepad++ swaps the foreground and background colours of the "Fold" style
    // so do the same thing here to stay compatible with its themes
    const int foldMarkerFore = themeBack(QStringLiteral("Fold"), 0xF3F3F3);
    const int foldMarkerBack = themeFore(QStringLiteral("Fold"), 0x808080);
    const int foldMarkerActive = themeFore(QStringLiteral("Fold active"), 0x0000FF);
    for (int i = SC_MARKNUM_FOLDEREND; i <= SC_MARKNUM_FOLDEROPEN; ++i) {
        editor->markerSetFore(i, foldMarkerFore);
        editor->markerSetBack(i, foldMarkerBack);
        editor->markerSetBackSelected(i, foldMarkerActive);
    }

    editor->setFoldMarginColour(true, themeFore(QStringLiteral("Fold margin"), 0xFFFFFF));
    editor->setFoldMarginHiColour(true, themeBack(QStringLiteral("Fold margin"), 0xE9E9E9));
}

void EditorManager::applyThemeToLanguageStyles(ScintillaNext *editor, const QStringList &lexerNames) const
{
    if (theme.isEmpty()) {
        return;
    }

    // The language definitions are made for a light background. Any style still using plain
    // black or white gets the theme's default colours so unknown languages stay readable
    const int defaultFore = editor->styleFore(STYLE_DEFAULT);
    const int defaultBack = editor->styleBack(STYLE_DEFAULT);

    for (int i = 0; i <= STYLE_MAX; ++i) {
        // Skip the predefined styles, they are handled by applyEditorColors()
        if (i >= STYLE_DEFAULT && i <= STYLE_LASTPREDEFINED) {
            continue;
        }

        if (editor->styleBack(i) == 0xFFFFFF) {
            editor->styleSetBack(i, defaultBack);
        }

        if (editor->styleFore(i) == 0x000000) {
            editor->styleSetFore(i, defaultFore);
        }
    }

    for (const QString &lexerName : lexerNames) {
        const QHash<int, ThemeStyle> styles = theme.stylesForLexer(lexerName);

        for (auto it = styles.constBegin(); it != styles.constEnd(); ++it) {
            const int styleId = it.key();
            const ThemeStyle &style = it.value();

            if (styleId < 0 || styleId > STYLE_MAX || (styleId >= STYLE_DEFAULT && styleId <= STYLE_LASTPREDEFINED)) {
                continue;
            }

            if (style.fore) {
                editor->styleSetFore(styleId, *style.fore);
            }

            if (style.back) {
                editor->styleSetBack(styleId, *style.back);
            }

            if (style.fontStyle) {
                editor->styleSetBold(styleId, *style.fontStyle & 1);
                editor->styleSetItalic(styleId, *style.fontStyle & 2);
                editor->styleSetUnderline(styleId, *style.fontStyle & 4);
            }
        }
    }
}
