function rgb(x)
    return ((x & 0xFF) << 16) | (x & 0xFF00) | ((x & 0xFF0000) >> 16)
end

local STYLE_DEFAULT = 32

-- Build the active theme table from the dark_mode global injected by C++.
-- Also called by NotepadNextApplication::refreshEditorTheme() on toggle.
function UpdateTheme()
    if dark_mode then
        theme = {
            default_fg = rgb(0xD4D4D4),
            default_bg = rgb(0x1E1E1E),
            light_fg   = rgb(0x000000),
            light_bg   = rgb(0xFFFFFF),
        }
    else
        theme = {
            default_fg = rgb(0x000000),
            default_bg = rgb(0xFFFFFF),
            light_fg   = rgb(0x000000),
            light_bg   = rgb(0xFFFFFF),
        }
    end
end

UpdateTheme()

-- Colors handed to Scintilla are 0xBBGGRR integers (see rgb() above).
local function channels(c)
    return c & 0xFF, (c >> 8) & 0xFF, (c >> 16) & 0xFF
end

-- WCAG 2.x relative luminance of a 0xBBGGRR color.
local function luminance(c)
    local function lin(v)
        v = v / 255
        return (v <= 0.03928) and (v / 12.92) or (((v + 0.055) / 1.055) ^ 2.4)
    end
    local r, g, b = channels(c)
    return 0.2126 * lin(r) + 0.7152 * lin(g) + 0.0722 * lin(b)
end

local function contrast(a, b)
    local la, lb = luminance(a), luminance(b)
    if la < lb then la, lb = lb, la end
    return (la + 0.05) / (lb + 0.05)
end

-- Mix a color towards white by t (0..1), keeping its hue.
local function lighten(c, t)
    local r, g, b = channels(c)
    r = math.floor(r + (255 - r) * t + 0.5)
    g = math.floor(g + (255 - g) * t + 0.5)
    b = math.floor(b + (255 - b) * t + 0.5)
    return r | (g << 8) | (b << 16)
end

-- Most language definitions were designed for a white background, so in dark mode
-- colors such as navy operators (0x000080) or pure blue keywords are unreadable.
-- Lighten just enough to reach WCAG AA contrast (4.5:1) against the background.
local MIN_CONTRAST = 4.5

function ReadableColor(fg, bg)
    if not dark_mode or contrast(fg, bg) >= MIN_CONTRAST then
        return fg
    end
    for step = 1, 20 do
        local candidate = lighten(fg, step * 0.05)
        if contrast(candidate, bg) >= MIN_CONTRAST then
            return candidate
        end
    end
    return theme.default_fg
end

function DetectLanguageFromContents(contents)
    for name, L in pairs(languages) do
        if L.first_line then
            for _, pattern in ipairs(L.first_line) do
                if string.match(contents, pattern) then
                    return name
                end
            end
        end
    end
    return "Text"
end

function FilterForLanguage(name)
    local extensions = {}
    local language_definition = languages[name]

    if not language_definition.extensions then
        return nil
    end

    for _, ext in ipairs(language_definition.extensions) do
        if #ext > 0 then
            extensions[#extensions + 1] = "*." .. ext
        end
    end

    return  name .. " Files (" .. table.concat(extensions, " ") .. ")"
end

function DialogFilters()
    local filters = {}

    for name, L in pairs(languages) do
        local filter = FilterForLanguage(name)
        if filter then
            filters[#filters + 1] = filter
        end
    end

    table.sort(filters, function (a, b) return a:lower() < b:lower() end)
    table.insert(filters, 1, "All Files (*)")

    return table.concat(filters, ";;")
end

function SetStyle(L)
    -- Apply theme base: STYLE_DEFAULT sets the canvas for styleClearAll().
    -- This ensures every style slot starts with the correct background color
    -- even for styles not explicitly listed in the language definition.
    editor.StyleFore[STYLE_DEFAULT] = theme.default_fg
    editor.StyleBack[STYLE_DEFAULT] = theme.default_bg
    editor:StyleClearAll()

    if L.styles then
        for _, style in pairs(L.styles) do
            -- Translate canonical light-mode colors to theme equivalents.
            -- Language files that specify black text on white background get
            -- auto-converted; deliberate syntax colors (blue, green, etc.)
            -- pass through unchanged since they are readable on dark backgrounds.
            local fg = (style.fgColor == theme.light_fg) and theme.default_fg or style.fgColor
            local bg = (style.bgColor == theme.light_bg) and theme.default_bg or style.bgColor
            fg = ReadableColor(fg, bg)
            editor.StyleFore[style.id] = fg
            editor.StyleBack[style.id] = bg

            if style.fontStyle then
                editor.StyleBold[style.id] = (style.fontStyle & 1 == 1)
                editor.StyleItalic[style.id] = (style.fontStyle & 2 == 2)
                editor.StyleUnderline[style.id] = (style.fontStyle & 4 == 4)
                editor.StyleEOLFilled[style.id] = (style.fontStyle & 8 == 8)
            end
        end
    end

    if L.keywords then
        for id, kw in pairs(L.keywords) do
            editor.KeyWords[id] = kw
        end
    end

    if L.properties then
        for p, v in pairs(L.properties) do
            editor.Property[p] = v
        end
    end
end

function SetLanguage(languageName)
    local L = languages[languageName]

    if not skip_tabs then
        editor.UseTabs = (L.tabSettings or "tabs") == "tabs"
    end

    if not skip_tabwidth then
        editor.TabWidth = L.tabSize or 4
    end

    editor.MarginWidthN[2] = L.disableFoldMargin and 0 or 16

    SetStyle(L)

    if L.additionalLanguages then
        for _, language in pairs(L.additionalLanguages) do
            SetStyle(languages[language])
        end
    end


    editor.Property["fold"] = "1"
    editor.Property["fold.compact"] = "0"
end

function GetLanguageKeywords(languageName)
    local L = languages[languageName]

    if not L or not L.keywords then
        return {}
    end

    local seen = {}

    local function collectKeywords(lang)
        if not lang then return end
        if lang.keywords then
            for _, kwString in pairs(lang.keywords) do
                for token in kwString:gmatch("%S+") do
                    seen[token] = true
                end
            end
        end
    end

    collectKeywords(L)

    if L.additionalLanguages then
        for _, language in pairs(L.additionalLanguages) do
            collectKeywords(languages[language])
        end
    end

    local result = {}
    for token, _ in pairs(seen) do
        result[#result + 1] = token
    end

    table.sort(result)

    return result
end

languages = {}
languages["ActionScript"] = require("actionscript")
languages["ADA"] = require("ada")
languages["Assembly"] = require("asm")
languages["ASN.1"] = require("asn1")
languages["asp"] = require("asp")
languages["autoIt"] = require("autoit")
languages["AviSynth"] = require("avs")
languages["BaanC"] = require("baanc")
languages["bash"] = require("bash")
languages["Batch"] = require("batch")
languages["BlitzBasic"] = require("blitzbasic")
languages["C"] = require("c")
languages["Caml"] = require("caml")
languages["CMakeFile"] = require("cmake")
languages["COBOL"] = require("cobol")
languages["Csound"] = require("csound")
languages["CoffeeScript"] = require("coffeescript")
languages["C++"] = require("cpp")
languages["C#"] = require("cs")
languages["CSS"] = require("css")
languages["CUE Sheet"] = require("cue")
languages["SCSS"] = require("scss")
languages["D"] = require("d")
languages["DIFF"] = require("diff")
languages["Erlang"] = require("erlang")
languages["ESCRIPT"] = require("escript")
languages["Forth"] = require("forth")
languages["Fortran (free form)"] = require("fortran")
languages["Fortran (fixed form)"] = require("fortran77")
languages["FreeBasic"] = require("freebasic")
languages["GUI4CLI"] = require("gui4cli")
languages["Go"] = require("go")
languages["Haskell"] = require("haskell")
languages["HTML"] = require("html")
languages["ini file"] = require("ini")
languages["InnoSetup"] = require("inno")
languages["Intel HEX"] = require("ihex")
languages["Java"] = require("java")
languages["JavaScript"] = require("javascript")
languages["JSON"] = require("json")
languages["KiXtart"] = require("kix")
languages["LISP"] = require("lisp")
languages["LaTeX"] = require("latex")
languages["Lua"] = require("lua")
languages["Less"] = require("less")
languages["Makefile"] = require("makefile")
languages["Markdown"] = require("markdown")
languages["Matlab"] = require("matlab")
languages["MMIXAL"] = require("mmixal")
languages["Nimrod"] = require("nimrod")
languages["Nix"] = require("nix")
languages["extended crontab"] = require("nncrontab")
languages["Dos Style"] = require("nfo")
languages["NSIS"] = require("nsis")
languages["OScript"] = require("oscript")
languages["Objective-C"] = require("objc")
languages["Pascal"] = require("pascal")
languages["Perl"] = require("perl")
languages["PHP"] = require("php")
languages["Postscript"] = require("postscript")
languages["PowerShell"] = require("powershell")
languages["Properties file"] = require("props")
languages["PureBasic"] = require("purebasic")
languages["Python"] = require("python")
languages["R"] = require("r")
languages["REBOL"] = require("rebol")
languages["registry"] = require("registry")
languages["RC"] = require("rc")
languages["Ruby"] = require("ruby")
languages["Rust"] = require("rust")
languages["Scheme"] = require("scheme")
languages["Smalltalk"] = require("smalltalk")
languages["spice"] = require("spice")
languages["SQL"] = require("sql")
languages["S-Record"] = require("srec")
languages["Swift"] = require("swift")
languages["TCL"] = require("tcl")
languages["Tektronix extended HEX"] = require("tehex")
languages["TeX"] = require("tex")
languages["Text"] = require("text")
languages["VB / VBS"] = require("vb")
languages["txt2tags"] = require("txt2tags")
languages["Verilog"] = require("verilog")
languages["VHDL"] = require("vhdl")
languages["Visual Prolog"] = require("visualprolog")
languages["XML"] = require("xml")
languages["YAML"] = require("yaml")
languages["Abaqus"] = require("abaqus")
