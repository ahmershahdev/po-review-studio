#include "clirunner.h"

#include "checks.h"
#include "glossary.h"
#include "pofile.h"

#include <KLocalizedString>

#include <QCommandLineParser>
#include <QCryptographicHash>
#include <QDirIterator>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>

using namespace Qt::Literals::StringLiterals;

namespace
{
struct Report {
    QString path;
    int line = 0;
    QString checkId;
    Severity severity = Severity::Warning;
    QString message;
    QString msgid;
};

QString severityName(Severity severity)
{
    return severity == Severity::Error ? u"error"_s : u"warning"_s;
}

QSet<QString> idList(const QString &value)
{
    QSet<QString> ids;
    for (const QString &id : value.split(u',', Qt::SkipEmptyParts)) {
        ids.insert(id.trimmed());
    }
    return ids;
}

QStringList collectFiles(const QStringList &inputs, QStringList *missing)
{
    QStringList files;
    for (const QString &input : inputs) {
        const QFileInfo info(input);
        if (info.isFile()) {
            files.append(input);
        } else if (info.isDir()) {
            QStringList found;
            QDirIterator it(input, {u"*.po"_s}, QDir::Files, QDirIterator::Subdirectories);
            while (it.hasNext()) {
                found.append(it.next());
            }
            found.sort();
            files += found;
        } else {
            missing->append(input);
        }
    }
    return files;
}

QString githubEscape(QString text, bool property)
{
    text.replace(u"%"_s, u"%25"_s).replace(u"\r"_s, u"%0D"_s).replace(u"\n"_s, u"%0A"_s);
    if (property) {
        text.replace(u":"_s, u"%3A"_s).replace(u","_s, u"%2C"_s);
    }
    return text;
}

QString shortened(const QString &text)
{
    QString line = text;
    line.replace(u'\n', u' ');
    if (line.size() > 60) {
        line = line.left(57) + u"..."_s;
    }
    return line;
}

void writeText(QTextStream &out, const QList<Report> &reports, int files)
{
    int errors = 0;
    for (const Report &report : reports) {
        out << report.path << ':' << report.line << ": " << severityName(report.severity) << ": " << report.message << " [" << report.checkId << "]\n";
        if (report.severity == Severity::Error) {
            ++errors;
        }
    }
    out << i18nc("errors, warnings, files", "%1, %2 in %3", i18np("1 error", "%1 errors", errors), i18np("1 warning", "%1 warnings", reports.size() - errors), i18np("1 file", "%1 files", files)) << '\n';
}

void writeJson(QTextStream &out, const QList<Report> &reports)
{
    QJsonArray array;
    for (const Report &report : reports) {
        array.append(QJsonObject{{u"file"_s, report.path},
                                 {u"line"_s, report.line},
                                 {u"check"_s, report.checkId},
                                 {u"severity"_s, severityName(report.severity)},
                                 {u"message"_s, report.message},
                                 {u"msgid"_s, report.msgid}});
    }
    out << QString::fromUtf8(QJsonDocument(array).toJson());
}

void writeGithub(QTextStream &out, const QList<Report> &reports)
{
    for (const Report &report : reports) {
        out << "::" << severityName(report.severity) << " file=" << githubEscape(report.path, true) << ",line=" << report.line
            << ",title=" << githubEscape(report.checkId, true) << "::" << githubEscape(report.message, false) << '\n';
    }
}

void writeGitlab(QTextStream &out, const QList<Report> &reports)
{
    QJsonArray array;
    for (const Report &report : reports) {
        const QString key = QStringList{report.path, report.checkId, report.msgid, report.message}.join(QChar(0x1F));
        const QString fingerprint = QString::fromLatin1(QCryptographicHash::hash(key.toUtf8(), QCryptographicHash::Md5).toHex());
        array.append(QJsonObject{{u"description"_s, report.message},
                                 {u"check_name"_s, report.checkId},
                                 {u"fingerprint"_s, fingerprint},
                                 {u"severity"_s, report.severity == Severity::Error ? u"major"_s : u"minor"_s},
                                 {u"location"_s, QJsonObject{{u"path"_s, report.path}, {u"lines"_s, QJsonObject{{u"begin"_s, report.line}}}}}});
    }
    out << QString::fromUtf8(QJsonDocument(array).toJson());
}
}

int runCli(const QStringList &arguments, QTextStream &out, QTextStream &err)
{
    QCommandLineParser parser;
    parser.setApplicationDescription(i18n("Check gettext translation files for common mistakes."));
    const QCommandLineOption helpOption = parser.addHelpOption();
    parser.addPositionalArgument(u"paths"_s, i18n("Files or folders to check. Folders are searched for .po files."), u"paths..."_s);
    const QCommandLineOption glossaryOption(u"glossary"_s, i18n("TBX glossary to check terms against."), u"file"_s);
    const QCommandLineOption formatOption(u"format"_s, i18n("Output format: text, json, github or gitlab."), u"format"_s, u"text"_s);
    const QCommandLineOption failOption(u"fail-on"_s, i18n("Lowest severity that makes the exit code 1: warning, error or never."), u"severity"_s, u"error"_s);
    const QCommandLineOption checksOption(u"checks"_s, i18n("Comma-separated check ids to run. Default: all."), u"ids"_s);
    const QCommandLineOption fixOption(u"fix"_s, i18n("Comma-separated check ids whose fixes are applied and saved before checking."), u"ids"_s);
    const QCommandLineOption listOption(u"list-checks"_s, i18n("List the available checks and exit."));
    parser.addOptions({glossaryOption, formatOption, failOption, checksOption, fixOption, listOption});

    if (!parser.parse(arguments)) {
        err << parser.errorText() << '\n';
        return 2;
    }
    if (parser.isSet(helpOption)) {
        out << parser.helpText();
        return 0;
    }

    Glossary glossary;
    if (parser.isSet(glossaryOption) && !glossary.load(parser.value(glossaryOption))) {
        err << i18n("Cannot load glossary %1: %2", parser.value(glossaryOption), glossary.errorString()) << '\n';
        return 2;
    }
    CheckList available = defaultChecks(&glossary);

    if (parser.isSet(listOption)) {
        for (const auto &check : available) {
            out << check->id() << '\t' << check->name() << (check->fixName().isEmpty() ? QString() : i18n(" (can fix)")) << '\n';
        }
        if (glossary.isEmpty()) {
            out << "glossary\t" << i18n("Glossary (needs --glossary)") << '\n';
        }
        return 0;
    }

    const QString format = parser.value(formatOption);
    if (!QStringList{u"text"_s, u"json"_s, u"github"_s, u"gitlab"_s}.contains(format)) {
        err << i18n("Unknown format: %1", format) << '\n';
        return 2;
    }
    const QString failOn = parser.value(failOption);
    if (!QStringList{u"warning"_s, u"error"_s, u"never"_s}.contains(failOn)) {
        err << i18n("Unknown severity for --fail-on: %1", failOn) << '\n';
        return 2;
    }

    QSet<QString> knownIds;
    QSet<QString> fixableIds;
    for (const auto &check : available) {
        knownIds.insert(check->id());
        if (!check->fixName().isEmpty()) {
            fixableIds.insert(check->id());
        }
    }
    const QSet<QString> wanted = idList(parser.value(checksOption));
    for (const QString &id : wanted) {
        if (!knownIds.contains(id)) {
            err << (id == u"glossary" ? i18n("The glossary check needs --glossary.") : i18n("Unknown check: %1", id)) << '\n';
            return 2;
        }
    }
    const QSet<QString> fixes = idList(parser.value(fixOption));
    for (const QString &id : fixes) {
        if (!fixableIds.contains(id)) {
            err << i18n("No fix for check: %1", id) << '\n';
            return 2;
        }
    }

    CheckList checks;
    for (auto &check : available) {
        if (wanted.isEmpty() || wanted.contains(check->id())) {
            checks.push_back(std::move(check));
        }
    }

    if (parser.positionalArguments().isEmpty()) {
        err << i18n("No files given.") << '\n' << parser.helpText();
        return 2;
    }
    QStringList missing;
    const QStringList files = collectFiles(parser.positionalArguments(), &missing);
    bool failedToRead = !missing.isEmpty();
    for (const QString &path : std::as_const(missing)) {
        err << path << ": " << i18n("No such file or folder.") << '\n';
    }

    const CheckList fixChecks = defaultChecks(&glossary);
    QList<Report> reports;
    for (const QString &path : files) {
        PoFile file;
        if (!file.load(path)) {
            err << path << ": " << file.errorString() << '\n';
            failedToRead = true;
            continue;
        }
        if (!fixes.isEmpty()) {
            int changed = 0;
            for (const auto &check : fixChecks) {
                if (fixes.contains(check->id())) {
                    changed += applyFix(file, *check);
                }
            }
            if (changed > 0) {
                if (!file.save()) {
                    err << path << ": " << file.errorString() << '\n';
                    failedToRead = true;
                    continue;
                }
                err << path << ": " << i18np("fixed 1 translation", "fixed %1 translations", changed) << '\n';
            }
        }
        for (const Issue &issue : runChecks(file, checks)) {
            const PoEntry &entry = file.entries().at(issue.entry);
            reports.append({path, entry.msgstrLine + 1, issue.checkId, issue.severity, issue.message, shortened(entry.msgid)});
        }
    }

    if (format == u"json") {
        writeJson(out, reports);
    } else if (format == u"github") {
        writeGithub(out, reports);
    } else if (format == u"gitlab") {
        writeGitlab(out, reports);
    } else {
        writeText(out, reports, int(files.size()));
    }

    if (failedToRead) {
        return 2;
    }
    for (const Report &report : std::as_const(reports)) {
        if (failOn == u"warning" || (failOn == u"error" && report.severity == Severity::Error)) {
            return 1;
        }
    }
    return 0;
}
