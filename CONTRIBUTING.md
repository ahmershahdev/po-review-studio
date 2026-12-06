# Contributing to PO Review Studio

Thank you for your interest. The repository is archived as a finished portfolio project, so issues and pull
requests are closed. Fork it to build on it. This guide explains how the code is organised and the rules it was
written to, so a fork can keep the same standard.

## Set up

Install Qt 6.5+, KDE Frameworks 6 (CoreAddons, I18n, Config, WidgetsAddons, XmlGui) and extra-cmake-modules (the
[README](README.md#building-from-source) lists the packages for Fedora and MSYS2), then:

```sh
cmake -B build -G Ninja
cmake --build build
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure
```

## Before you open a pull request

```sh
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure

cmake -B build-cov -G Ninja -DCMAKE_CXX_FLAGS=--coverage
cmake --build build-cov
QT_QPA_PLATFORM=offscreen ctest --test-dir build-cov
gcovr -r . --filter src/ --exclude src/app/main.cpp --merge-lines --fail-under-line 100 build-cov
```

CI runs the same steps on Fedora and fails under 100% line coverage. New code comes with the tests that cover it.

## Where things go

- **`src/core`** has no GUI code: the parser, the checks, the glossary and the translation memory. Anything that
  both the window and the command line need belongs here.
- **`src/app`** is the KXMLGUI window. Menus and the toolbar are defined in `poreviewstudioui.rc`.
- **`src/cli`** is `po-review-check`. `runCli()` takes its output streams as arguments, so tests can call it
  directly.

## Adding a check

1. Subclass `Check` in `src/core/checks.cpp`. Give it a stable lower-case `id()` (the command line uses it) and a
   translatable `name()`.
2. Report problems from `checkEntry()` with `Severity::Error` for definite mistakes and `Severity::Warning` for
   things worth a look.
3. If the problem has exactly one correct fix, override `fixName()` and `fix()`. It then appears in the Tools menu
   and works with `--fix`.
4. Add it to `defaultChecks()`, and add cases to `autotests/checkstest.cpp`, including entries it must not flag.

## House rules

- **Comments explain why, never what.** Add one only where the code cannot say it: a format quirk, a non-obvious
  constraint, a workaround. No commented-out code and no section banners.
- **Never rewrite what the user did not change.** Saving must leave every untouched entry byte for byte as it was.
  `pofiletest` checks this against tricky input. Keep it passing.
- **User-visible strings go through `i18n()`** or `i18nc()` with a context where the meaning is ambiguous.
- **Right-to-left text works both ways.** Do not assume left alignment, and test with Urdu or Arabic.
- Keep pull requests focused: one change, its tests, and a short description of why.

## Commit messages

Imperative mood, under 72 characters for the subject: `Add a check for unclosed HTML tags`.

## Conduct

Everyone taking part follows the [code of conduct](CODE_OF_CONDUCT.md).
