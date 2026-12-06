<p align="center">
  <img src="data/icons/poreviewstudio.svg" width="112" height="112" alt="PO Review Studio logo: a translation file with source and translated lines and a green check mark">
</p>

<h1 align="center">PO Review Studio</h1>

<p align="center"><em>Catch the translation mistakes a reviewer's eye slides past.</em></p>

<p align="center">
  <a href="https://github.com/ahmershahdev/po-review-studio/actions/workflows/ci.yml"><img src="https://github.com/ahmershahdev/po-review-studio/actions/workflows/ci.yml/badge.svg" alt="CI status"></a>
  <a href="https://github.com/ahmershahdev/po-review-studio/releases/latest"><img src="https://img.shields.io/github/v/release/ahmershahdev/po-review-studio?color=1d6fb8" alt="Latest release"></a>
  <img src="https://img.shields.io/badge/line%20coverage-100%25-27ae60" alt="Line coverage 100%, enforced in CI">
  <a href="LICENSE"><img src="https://img.shields.io/badge/licence-GPL--2.0--or--later-3daee9" alt="GPL-2.0-or-later licence"></a>
  <img src="https://img.shields.io/badge/Qt-6-41cd52?logo=qt&logoColor=white" alt="Qt 6">
  <img src="https://img.shields.io/badge/KDE%20Frameworks-6-1d99f3?logo=kde&logoColor=white" alt="KDE Frameworks 6">
</p>

PO Review Studio is a desktop tool for reviewing gettext `.po` translation files, built in C++ with Qt 6 and KDE
Frameworks 6. It checks for problems people miss when reading by eye: a `%2` that went missing, an empty plural
form, an invisible right-to-left mark the source never had, an Arabic `ي` typed into Urdu text, or a glossary
term translated two different ways. Most of them can be fixed in one step. The same checks run on the command line
for CI, with GitHub and GitLab output.

<p align="center">
  <img src="docs/screenshots/main-window.png" width="49%" alt="The main window: the entry list, the source and translation editors, and the issues found in the selected entry">
  <img src="docs/screenshots/translation-memory.png" width="49%" alt="The Translation Memory tab suggesting an earlier translation of the selected entry">
</p>

**Walkthrough (1:20):** [watch the narrated video](https://ahmershah.dev/projects/po-review-studio/walkthrough-720.mp4)
· **Project page:** [ahmershah.dev/projects/po-review-studio](https://ahmershah.dev/projects/po-review-studio)
· **Case study:** [Building PO Review Studio](https://ahmershah.dev/blogs/po-review-studio-case-study-reviewing-translations-before-they-ship)
· **Article:** [The letter that looks right](https://ahmershah.dev/blogs/the-letter-that-looks-right)

> [!NOTE]
> Version 0.1.0 is complete and the repository is archived (read-only) as a portfolio project. The code, the
> release and the [wiki](https://github.com/ahmershahdev/po-review-studio/wiki) stay available.

## Contents

- [Features](#features)
- [Download](#download)
- [Using it](#using-it)
- [Command line](#command-line)
- [Architecture](#architecture)
- [Building from source](#building-from-source)
- [Testing](#testing)
- [Project layout](#project-layout)
- [Contributing, security and conduct](#contributing-security-and-conduct)
- [Licence](#licence)

## Features

| Check | Finds | Batch fix |
| --- | --- | --- |
| `placeholders` | Placeholders missing from the translation or not in the source: Qt/KDE `%1`, printf `%s`, Python `%(name)s`, `{name}` | |
| `plural-forms` | A wrong number of plural forms, empty forms, a missing `Plural-Forms` header | |
| `bidi-marks` | Invisible direction marks the source does not have; embeddings and isolates left open | Yes |
| `script-mix` | Arabic letters in Urdu or Persian text, Urdu letters in Arabic text | Yes |
| `edge-whitespace` | A leading or trailing space or newline in only one of source and translation | |
| `glossary` | A glossary term whose approved translation is not used | |

- **Side-by-side review.** Source and translation editors with automatic text direction, plural forms in tabs,
  and checks that re-run as you type.
- **Saves only what you changed.** Every entry you did not edit is written back byte for byte: comments, line
  wrapping, obsolete entries, CRLF line endings and a BOM all survive. 1,307 real `.po` files from two projects
  round-trip unchanged.
- **Glossary.** Reads TBX, the format Lokalize uses. Matching ignores case and `&` accelerators and accepts
  simple plurals.
- **Translation memory.** Point it at a folder of `.po` files in the same language. Exact matches are listed first,
  then similar text scored by how many words differ. Double-click a suggestion to use it.
- **Command-line tool.** `po-review-check` gives a non-zero exit code when it finds problems, and prints compiler-style
  text, JSON, GitHub workflow annotations or a GitLab Code Quality report.

## Download

The [latest release](https://github.com/ahmershahdev/po-review-studio/releases/latest) has a portable Windows build.
Unzip it and run `poreviewstudio.exe` or `po-review-check.exe`. Nothing needs installing, and it has been tested on
a Windows PC without MSYS2 or Qt. On Linux, [build from source](#building-from-source).

## Using it

1. **File → Open** (Ctrl+O) a `.po` file. The table lists every entry with its state and issue count.
2. Select an entry. The **Issues** tab says what is wrong, the **Glossary** tab shows the approved terms it uses,
   and **Translation Memory** shows earlier translations of similar text.
3. Edit the translation. The checks re-run 300 ms after you stop typing.
4. **Tools → Replace Arabic and Urdu Letters** and **Tools → Remove Stray Direction Marks** fix every entry at once.
5. **View → Show Only Entries with Issues** hides the clean entries. **Edit → Mark as Fuzzy** (Ctrl+U) toggles the
   fuzzy flag.
6. **File → Save** (Ctrl+S). If you close the window with unsaved changes, it asks first.

The glossary (**Tools → Load Glossary…**) and the memory folder (**Tools → Set Translation Memory Folder…**) are
remembered for next time. The [User Guide](https://github.com/ahmershahdev/po-review-studio/wiki/User-Guide) has more detail.

## Command line

`po-review-check` runs the same checks without the window, for scripts and CI:

<p align="center"><img src="docs/screenshots/command-line.png" width="80%" alt="po-review-check finds two errors and six warnings in an Urdu file, exits 1, then applies the batch fixes"></p>

```sh
po-review-check po/                                  # every .po file under po/, compiler-style output
po-review-check --format github --fail-on warning po/ur/
po-review-check --format gitlab po/ > gl-code-quality-report.json
po-review-check --glossary terms.tbx --checks glossary,placeholders app.po
po-review-check --fix script-mix,bidi-marks ur.po    # apply the batch fixes and save
po-review-check --list-checks
```

| Exit code | Meaning |
| --- | --- |
| 0 | Nothing at or above `--fail-on` (default `error`) was found |
| 1 | Something was |
| 2 | A usage error, or a file that could not be read |

A GitHub Actions step:

```yaml
- name: Review translations
  run: po-review-check --format github --fail-on warning po/
```

## Architecture

Everything that reads, checks and writes files is in `poreviewcore`, a library with no GUI code. The window and the
command-line tool are two thin front ends on top of it, so they report exactly the same issues.

```mermaid
flowchart LR
    po[(.po files)] --> parser
    tbx[(TBX glossary)] --> glossary
    folder[(Folder of .po files)] --> memory

    subgraph core [poreviewcore: no GUI]
        parser[PoFile<br/>parse, edit, save byte for byte]
        checks[Checks<br/>placeholders · plural forms · direction marks<br/>Arabic and Urdu letters · whitespace · glossary]
        glossary[Glossary<br/>TBX terms]
        memory[TranslationMemory<br/>exact and word-level matches]
    end

    subgraph gui [poreviewstudio: KXMLGUI window]
        window[MainWindow]
        model[EntryModel]
    end

    subgraph cli [po-review-check]
        runner[CLI runner]
    end

    parser --> checks
    glossary --> checks
    window --> model --> parser
    window --> checks
    window --> memory
    runner --> parser
    runner --> checks
    runner --> out[[text · JSON · GitHub annotations · GitLab Code Quality]]
```

The data model is small. A file is a list of entries plus the raw lines they came from; each check turns a file into
a list of issues, and checks that can fix an entry say so:

```mermaid
classDiagram
    class PoFile {
        +load(path) bool
        +save(path) bool
        +setTranslation(index, form, text) bool
        +setFuzzy(index, fuzzy) bool
        +entries() List~PoEntry~
        +language() String
        +pluralFormCount() int
    }
    class PoEntry {
        msgctxt
        msgid
        msgidPlural
        msgstr: list, one per plural form
        flags
        obsolete
        modified
    }
    class Check {
        <<abstract>>
        +id() String
        +checkEntry(file, index, issues)
        +fixName() String
        +fix(file, index, form) String
    }
    class Issue {
        entry
        form
        checkId
        severity: Warning or Error
        message
    }
    PoFile "1" *-- "many" PoEntry
    Check ..> PoFile : reads
    Check ..> Issue : reports
    Check <|-- PlaceholderCheck
    Check <|-- PluralCheck
    Check <|-- BidiCheck
    Check <|-- ScriptCheck
    Check <|-- EdgeWhitespaceCheck
    Check <|-- GlossaryCheck
```

Saving rewrites only the entries you changed. The parser remembers where each entry starts and ends in the original
lines, so everything else is copied through untouched:

```mermaid
sequenceDiagram
    actor Reviewer
    participant Window as MainWindow
    participant File as PoFile
    participant Checks
    Reviewer->>Window: types in the translation editor
    Window->>File: setTranslation(entry, form, text)
    Note over File: entry marked modified
    Window->>Window: wait 300 ms after the last key
    Window->>Checks: runChecks(file)
    Checks-->>Window: issues
    Window-->>Reviewer: issue counts, Issues tab, status bar
    Reviewer->>Window: Save (Ctrl+S)
    Window->>File: save()
    Note over File: modified entries are re-serialised,<br/>all other lines are copied unchanged
    File-->>Window: written atomically (QSaveFile)
```

There is no database, so there is no ERD. Settings (the glossary path and the memory folder) live in a KConfig file.

## Building from source

Needs CMake 3.22+, a C++17 compiler, Qt 6.5+ and KDE Frameworks 6 (CoreAddons, I18n, Config, WidgetsAddons,
XmlGui) with extra-cmake-modules.

```sh
# Fedora
sudo dnf install cmake ninja-build gcc-c++ extra-cmake-modules qt6-qtbase-devel \
    kf6-kcoreaddons-devel kf6-ki18n-devel kf6-kconfig-devel kf6-kwidgetsaddons-devel kf6-kxmlgui-devel

cmake -B build -G Ninja
cmake --build build
./build/bin/poreviewstudio file.po
```

On Windows, the same commands work in an MSYS2 UCRT64 shell after:

```sh
pacman -S mingw-w64-ucrt-x86_64-{gcc,cmake,ninja,qt6-base,extra-cmake-modules,ki18n,kcoreaddons,kxmlgui,breeze-icons}
```

## Testing

```sh
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure
```

142 test cases and 3 command-line runs. Unit tests cover the parser, every check, the glossary, the translation
memory and the CLI. The GUI tests use the real window the way a person does: they click rows, tabs and toolbar
buttons, type text, press Ctrl+O/S/U/Z, and answer the file and save dialogs.

CI builds on Fedora with `--coverage`, runs the tests as a non-root user, and fails if line coverage drops below
100% (branch coverage is 93%). Only the GUI's `main()` is left out, since all it does is start the event loop. One
GUI test found a real bug before release: the window's menu and toolbar definition was compiled into the executable
instead of the library, so any other host got a window with no menus.

## Project layout

```text
src/core/        PoFile, PoEntry, Checks, Glossary, TranslationMemory: no GUI code
src/app/         MainWindow, EntryModel, poreviewstudioui.rc, main.cpp
src/cli/         po-review-check: options, output formats, exit codes
autotests/       QtTest unit and GUI tests, plus sample .po, TBX and memory files
data/icons/      The logo as SVG and PNG, used for the window and the .exe icon
docs/screenshots/
```

## Contributing, security and conduct

- [CONTRIBUTING.md](CONTRIBUTING.md): build, tests, house rules and how to add a check.
- [SECURITY.md](SECURITY.md): how to report a vulnerability privately.
- [CODE_OF_CONDUCT.md](CODE_OF_CONDUCT.md)
- [llms.txt](llms.txt) and [llms-full.txt](llms-full.txt): a summary of the project for AI assistants.

The repository is archived, so issues and pull requests are closed. A fork is the way to build on it.

## Licence

GPL-2.0-or-later. See [LICENSE](LICENSE). Built by [Syed Ahmer Shah](https://ahmershah.dev) as a Season of KDE
portfolio project.
