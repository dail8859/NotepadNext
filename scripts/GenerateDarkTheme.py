#!/usr/bin/env python3
"""Generates src/themes/Dark.xml from the language definitions in src/languages

Usage: python3 scripts/GenerateDarkTheme.py src
"""
import os
import re
import sys
from xml.sax.saxutils import escape

BACKGROUND = "1E1E1E"
FOREGROUND = "D4D4D4"

COLORS = {
    "error": "F44747",
    "comment": "6A9955",
    "comment_keyword": "608B4E",
    "task": "C586C0",
    "preprocessor": "C586C0",
    "regex": "D16969",
    "escape": "D7BA7D",
    "string": "CE9178",
    "number": "B5CEA8",
    "type": "4EC9B0",
    "function": "DCDCAA",
    "header": "569CD6",
    "link": "4FC1FF",
    "list": "6796E6",
    "keyword": "569CD6",
    "attribute": "9CDCFE",
    "variable": "9CDCFE",
    "constant": "4FC1FF",
    "added": "81B88B",
    "deleted": "F14C4C",
    "default": FOREGROUND,
}


def has(name, *words):
    return any(w in name for w in words)


def classify(name):
    n = name.upper()

    if n.startswith("SCE_MARKDOWN_"):
        if has(n, "HEADER", "HRULE"):
            return "header"
        if has(n, "CODE"):
            return "string"
        if has(n, "LINK"):
            return "link"
        if has(n, "LIST_ITEM"):
            return "list"
        if has(n, "PRECHAR"):
            return "comment"
        return "default"

    if n == "ADDED":
        return "added"
    if n == "DELETED":
        return "deleted"
    if has(n, "ERROR", "WRONG", "ILLEGAL", "GARBAGE", "NOT CLOSED", "STRINGEOL", "UNKNOWN"):
        return "error"
    if has(n, "TASK"):
        return "task"
    if has(n, "COMMENT") or n in ("POD", "DSC VALUE"):
        if has(n, "KEYWORD", "HELPER", "MACRO"):
            return "comment_keyword"
        return "comment"
    if has(n, "PREPROC", "DIRECTIVE", "MACRO", "IFDEF", "IF DEFINE", "PRAGMA") or n == "IMPORT":
        return "preprocessor"
    if has(n, "REGEX", "REGSUBST"):
        return "regex"
    if has(n, "ESCAPE"):
        return "escape"
    if has(n, "STRING", "CHARACTER", "QUOTE", "VERBATIM", "BACKTICK", "LITERAL", "CDATA", "HERE ",
           "TRIPLE", "URI", "PATH", "DEFVAL", "VALUE"):
        return "string"
    if has(n, "NUMBER", "HEX", "DIGIT", "MONEY", "NUMERIC"):
        return "number"
    if has(n.replace("INSTRUCTION", ""), "TYPE", "CLASS", "STRUCT", "ENUM", "MODULE", "PACKAGE", "NAMESPACE", "BUILTIN"):
        return "type"
    if has(n, "FUNC", "METHOD", "PROCEDURE"):
        return "function"
    if has(n, "HEADER", "SECTION") or re.fullmatch(r"H[1-6]", n):
        return "header"
    if has(n, "TAG"):
        return "keyword"
    if has(n, "ATTRIBUTE", "PROPERTY", "PARAM", "OPTION") or n == "KEY":
        return "attribute"
    if has(n, "KEYWORD", "KEWORD", "WORD", "INSTRUCTION", "INSTR", "RESERVED", "COMMAND", "STATEMENT",
           "KWS", "OPCODE", "CONTROL", "RETURN") or n in ("SELF", "SUPER", "NIL"):
        return "keyword"
    if has(n, "VARIABLE", "VAR", "SCALAR", "ARRAY", "INSTANCE", "REGISTER", "GLOBAL", "ENTITY"):
        return "variable"
    if has(n, "LABEL", "CONSTANT", "PREDEFINED", "ADDRESS", "TARGET"):
        return "constant"
    return "default"


# Some style names in the language definitions have typos. The names are just informative
# so fix them here to keep the spell checker happy
NAME_FIXES = {
    "BUILIN": "BUILTIN",
    "KEWORD": "KEYWORD",
    "DIVSION": "DIVISION",
}


def display_name(name):
    for wrong, right in NAME_FIXES.items():
        name = name.replace(wrong, right)
    return escape(name, {'"': "&quot;"})


STYLE_RE = re.compile(r'\["([^"]*)"\]\s*=\s*\{\s*id\s*=\s*(\d+)', re.S)


def main():
    src = sys.argv[1]
    lang_dir = os.path.join(src, "languages")

    lines = [
        '<?xml version="1.0" encoding="UTF-8" ?>',
        '<!--',
        '    Dark theme for Notepad Next',
        '',
        '    Uses the same format as Notepad++ themes. The language styles were generated from',
        '    the language definitions in src/languages by scripts/GenerateDarkTheme.py',
        '-->',
        '<NotepadPlus>',
        '    <LexerStyles>',
    ]

    for file_name in sorted(os.listdir(lang_dir)):
        if not file_name.endswith(".lua"):
            continue

        lexer_name = file_name[:-4]
        with open(os.path.join(lang_dir, file_name), encoding="utf-8") as f:
            styles = STYLE_RE.findall(f.read())

        if not styles:
            continue

        lines.append(f'        <LexerType name="{lexer_name}">')
        for name, style_id in styles:
            color = COLORS[classify(name)]
            escaped_name = display_name(name)
            lines.append(f'            <WordsStyle name="{escaped_name}" styleID="{style_id}" fgColor="{color}" bgColor="{BACKGROUND}" />')
        lines.append('        </LexerType>')

    lines += [
        '    </LexerStyles>',
        '    <GlobalStyles>',
        f'        <WidgetStyle name="Default Style" styleID="32" fgColor="{FOREGROUND}" bgColor="{BACKGROUND}" />',
        f'        <WidgetStyle name="Line number margin" styleID="33" fgColor="858585" bgColor="{BACKGROUND}" />',
        f'        <WidgetStyle name="Brace highlight style" styleID="34" fgColor="FFD700" bgColor="{BACKGROUND}" />',
        f'        <WidgetStyle name="Bad brace colour" styleID="35" fgColor="F44747" bgColor="{BACKGROUND}" />',
        f'        <WidgetStyle name="Indent guideline style" styleID="37" fgColor="404040" bgColor="{BACKGROUND}" />',
        '        <WidgetStyle name="Current line background colour" styleID="0" bgColor="2A2D2E" />',
        '        <WidgetStyle name="Selected text colour" styleID="0" bgColor="264F78" />',
        '        <WidgetStyle name="Caret colour" styleID="2069" fgColor="AEAFAD" />',
        '        <WidgetStyle name="Edge colour" styleID="0" fgColor="3C3C3C" />',
        '        <WidgetStyle name="White space symbol" styleID="0" fgColor="404040" />',
        f'        <WidgetStyle name="Fold" styleID="0" fgColor="808080" bgColor="{BACKGROUND}" />',
        '        <WidgetStyle name="Fold active" styleID="0" fgColor="D4D4D4" />',
        f'        <WidgetStyle name="Fold margin" styleID="0" fgColor="{BACKGROUND}" bgColor="{BACKGROUND}" />',
        '    </GlobalStyles>',
        '</NotepadPlus>',
        '',
    ]

    out_dir = os.path.join(src, "themes")
    os.makedirs(out_dir, exist_ok=True)
    with open(os.path.join(out_dir, "Dark.xml"), "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines))


if __name__ == "__main__":
    main()
