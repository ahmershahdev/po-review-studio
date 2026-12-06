# Security policy

## Reporting a vulnerability

Please do not open a public issue. Report it privately through
[GitHub security advisories](https://github.com/ahmershahdev/po-review-studio/security/advisories/new) or by email
to support@ahmershah.dev. Include the version, the file that triggers the problem (or a minimal copy of it), the
steps to reproduce and the impact you expect.

You will get an acknowledgement within 3 working days and a fix or mitigation plan within 14. Reporters are credited
in the release notes unless they ask not to be.

## Supported versions

| Version | Supported |
| --- | --- |
| 0.1.x | Yes |

The repository is archived. A confirmed vulnerability is still fixed in a new 0.1.x release.

## Scope

PO Review Studio opens files you give it: `.po` catalogues, TBX glossaries and folders of `.po` files for the
translation memory. In scope:

- A crafted `.po` or TBX file that crashes the program, hangs it, uses unbounded memory, or makes it write
  anywhere other than the file being saved.
- Saving that corrupts entries you did not edit.
- `po-review-check --fix` changing files it was not given.
- The portable Windows build loading a DLL from outside its own folder.

Out of scope: problems that need an attacker who can already change your files or your `PATH`, and bugs in Qt or KDE
Frameworks themselves (report those upstream).

## What the project already does

- Files are written with `QSaveFile`, so a failed save never leaves a half-written file.
- The TBX reader uses `QXmlStreamReader`, which does not fetch external entities.
- The parser and every check are covered by tests, including malformed input; CI fails below 100% line coverage.
- Secret scanning with push protection and Dependabot alerts are enabled on the repository.
