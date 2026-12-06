<p align="center"><img src="data/icons/poreviewstudio.svg" width="128" alt="PO Review Studio logo"></p>

# PO Review Studio

A desktop tool for reviewing gettext `.po` translation files, built with Qt 6 and KDE Frameworks. It runs checks
reviewers otherwise do by eye: missing or changed placeholders, wrong plural forms, stray RTL marks, glossary
terms, and Arabic letters typed in Urdu text (and the other way round).

![Main window: the entry list, the source and translation editors, and the issues found in the selected entry](docs/screenshots/main-window.png)

![Translation memory suggestions for the selected entry](docs/screenshots/translation-memory.png)

## Features

- Open a `.po` file and review entries side by side
- Rule-based checks, with batch fixes
- Glossary and translation memory panes
- A command-line mode for CI

## Stack

C++17, Qt 6, KDE Frameworks 6 (KXMLGUI, KConfig, KI18n), CMake, QtTest.

## Status

Opens a UTF-8 `.po` file, lists its entries and runs five checks (placeholders, plural forms, direction marks,
Arabic/Urdu letters, leading and trailing whitespace). Translations can be edited and saved; entries you don't
touch are written back byte for byte. Fuzzy flags can be toggled, and two batch fixes replace Arabic/Urdu letters
and remove stray direction marks.

A TBX glossary (the format Lokalize uses) adds a glossary check and a pane with the terms found in the current
entry. A translation memory built from a folder of `.po` files in the same language suggests earlier translations,
exact matches first. Double-click a suggestion to use it.

## Command line

`po-review-check` runs the same checks without the GUI, for scripts and CI:

```sh
po-review-check po/                         # all .po files under po/, compiler-style output
po-review-check --format gitlab po/ > gl-code-quality-report.json
po-review-check --format github --fail-on warning po/ur/
po-review-check --glossary terms.tbx --checks glossary,placeholders app.po
po-review-check --fix script-mix,bidi-marks ur.po   # apply the batch fixes and save
po-review-check --list-checks
```

Output formats are `text`, `json`, `github` (workflow annotations) and `gitlab` (Code Quality report). The exit
code is 0 when nothing at or above `--fail-on` (default `error`) was found, 1 when something was, and 2 for usage
errors or files that can't be read.

## Download

A portable Windows build is attached to each [release](https://github.com/ahmershahdev/po-review-studio/releases):
unzip it and run `poreviewstudio.exe` or `po-review-check.exe`. On Linux, build from source.

## Building

On Linux, install Qt 6 and the KF6 development packages (CoreAddons, I18n, XmlGui, extra-cmake-modules), then:

```sh
cmake -B build -G Ninja
cmake --build build
ctest --test-dir build --output-on-failure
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

Unit tests cover the parser, the checks, the glossary, the translation memory and the CLI. The GUI tests drive the
real window the way a user does: clicking rows, tabs and toolbar buttons, typing, keyboard shortcuts, and answering
file and save dialogs. CI builds with `--coverage` and fails if line coverage drops below 100% (the GUI's `main()`
is left out; it only starts the event loop).

## License

GPL-2.0-or-later. See [LICENSE](LICENSE).
