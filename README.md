# PO Review Studio

A desktop tool for reviewing gettext `.po` translation files, built with Qt 6 and KDE Frameworks. It runs checks
reviewers otherwise do by eye: missing or changed placeholders, wrong plural forms, stray RTL marks, glossary
terms, and Arabic letters typed in Urdu text (and the other way round).

## Planned features

- Open a `.po` file and review entries side by side
- Rule-based checks, with batch fixes
- Glossary and translation memory panes
- A command-line mode for CI

## Stack

C++17, Qt 6, KDE Frameworks 6 (KXMLGUI, KConfig, KI18n), CMake, QtTest.

## Status

Not started yet. First milestone: open a `.po` file, list its entries and run five checks.

## License

GPL-2.0-or-later. See [LICENSE](LICENSE).
