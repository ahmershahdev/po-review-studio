#include "checks.h"

#include <KLocalizedString>

#include <QMap>
#include <QRegularExpression>

#include <algorithm>

using namespace Qt::Literals::StringLiterals;

namespace
{
void addIssue(QList<Issue> &issues, const Check &check, int entry, int form, Severity severity, const QString &message)
{
    issues.append({entry, form, check.id(), severity, message});
}

QString codePoint(char16_t c)
{
    return u"U+"_s + QString::number(c, 16).toUpper().rightJustified(4, u'0');
}

QStringList difference(QStringList a, const QStringList &b)
{
    for (const QString &s : b) {
        a.removeOne(s);
    }
    return a;
}

QStringList placeholders(const QString &text, const PoEntry &entry)
{
    static const QRegularExpression printfRe(
        u"%(?:\\d+\\$)?[-+ 0#']*(?:\\d+|\\*)?(?:\\.(?:\\d+|\\*))?(?:hh|h|ll|l|L|q|j|z|t)?[diouxXeEfFgGaAcspn%]"_s);
    static const QRegularExpression pythonRe(u"%\\([^)]*\\)[-+ 0#]*(?:\\d+|\\*)?(?:\\.(?:\\d+|\\*))?[diouxXeEfFgGcrsa]"_s);
    static const QRegularExpression qtRe(u"%L?(\\d{1,2})"_s);
    static const QRegularExpression braceRe(u"\\{\\{|\\}\\}|\\{[^{}\\s]*\\}"_s);

    bool anyFormat = false;
    for (const QString &flag : entry.flags) {
        if (flag.endsWith(u"-format")) {
            anyFormat = true;
        }
    }
    const bool python = entry.hasFlag(u"python-format");
    const bool printf = python || entry.hasFlag(u"c-format");
    const bool qt = entry.hasFlag(u"qt-format") || entry.hasFlag(u"kde-format") || !anyFormat;
    const bool brace = entry.hasFlag(u"python-brace-format");

    QStringList result;
    const auto collect = [&](const QRegularExpression &re) {
        auto it = re.globalMatch(text);
        while (it.hasNext()) {
            const QString match = it.next().captured(0);
            if (match != u"%%" && match != u"{{" && match != u"}}") {
                result.append(match);
            }
        }
    };
    if (printf) {
        collect(printfRe);
    }
    if (python) {
        collect(pythonRe);
    }
    if (brace) {
        collect(braceRe);
    }
    if (qt) {
        auto it = qtRe.globalMatch(text);
        while (it.hasNext()) {
            result.append(u"%"_s + it.next().captured(1));
        }
    }
    return result;
}

class PlaceholderCheck : public Check
{
public:
    QString id() const override
    {
        return u"placeholders"_s;
    }

    QString name() const override
    {
        return i18n("Placeholders");
    }

    void checkEntry(const PoFile &file, int index, QList<Issue> &issues) const override
    {
        const PoEntry &entry = file.entries().at(index);
        if (entry.isUntranslated()) {
            return;
        }
        if (!entry.plural) {
            const QStringList source = placeholders(entry.msgid, entry);
            const QStringList translation = placeholders(entry.msgstr.value(0), entry);
            report(issues, index, 0, difference(source, translation), difference(translation, source));
            return;
        }

        QStringList source = placeholders(entry.msgid, entry) + placeholders(entry.msgidPlural, entry);
        source.removeDuplicates();
        QStringList used;
        for (int form = 0; form < entry.msgstr.size(); ++form) {
            if (entry.msgstr.at(form).isEmpty()) {
                continue;
            }
            const QStringList translation = placeholders(entry.msgstr.at(form), entry);
            QStringList extra;
            for (const QString &p : translation) {
                if (!source.contains(p)) {
                    extra.append(p);
                }
            }
            report(issues, index, form, {}, extra);
            used.append(translation);
        }
        QStringList missing;
        for (const QString &p : std::as_const(source)) {
            if (!used.contains(p)) {
                missing.append(p);
            }
        }
        report(issues, index, -1, missing, {});
    }

private:
    void report(QList<Issue> &issues, int index, int form, const QStringList &missing, const QStringList &extra) const
    {
        if (!missing.isEmpty()) {
            addIssue(issues, *this, index, form, Severity::Error, i18n("Missing in the translation: %1", missing.join(u", "_s)));
        }
        if (!extra.isEmpty()) {
            addIssue(issues, *this, index, form, Severity::Error, i18n("Not in the source: %1", extra.join(u", "_s)));
        }
    }
};

class PluralCheck : public Check
{
public:
    QString id() const override
    {
        return u"plural-forms"_s;
    }

    QString name() const override
    {
        return i18n("Plural forms");
    }

    void checkFile(const PoFile &file, QList<Issue> &issues) const override
    {
        if (file.pluralFormCount() >= 0) {
            return;
        }
        const QList<PoEntry> &entries = file.entries();
        for (int i = 0; i < entries.size(); ++i) {
            if (entries.at(i).plural && !entries.at(i).obsolete) {
                addIssue(issues, *this, i, -1, Severity::Warning, i18n("The file has no Plural-Forms header, so plural forms cannot be checked."));
                return;
            }
        }
    }

    void checkEntry(const PoFile &file, int index, QList<Issue> &issues) const override
    {
        const PoEntry &entry = file.entries().at(index);
        if (!entry.plural) {
            if (entry.msgstr.size() > 1) {
                addIssue(issues, *this, index, -1, Severity::Error, i18n("The entry has plural translations but no msgid_plural."));
            }
            return;
        }
        const int expected = file.pluralFormCount();
        if (expected > 0 && entry.msgstr.size() != expected) {
            addIssue(issues, *this, index, -1, Severity::Error, i18n("Expected %1 plural forms, found %2.", expected, entry.msgstr.size()));
        }
        if (entry.isUntranslated()) {
            return;
        }
        for (int form = 0; form < entry.msgstr.size(); ++form) {
            if (entry.msgstr.at(form).isEmpty()) {
                addIssue(issues, *this, index, form, Severity::Warning, i18n("Plural form %1 is empty.", form));
            }
        }
    }
};

class BidiCheck : public Check
{
public:
    QString id() const override
    {
        return u"bidi-marks"_s;
    }

    QString name() const override
    {
        return i18n("Direction marks");
    }

    QString fixName() const override
    {
        return i18n("Remove Stray Direction Marks");
    }

    QString fix(const PoFile &file, int index, int form) const override
    {
        const PoEntry &entry = file.entries().at(index);
        QString text = entry.msgstr.value(form);
        const QString source = entry.sourceForForm(form);
        for (const char16_t mark : {char16_t(0x061C), char16_t(0x200E), char16_t(0x200F)}) {
            if (!source.contains(QChar(mark))) {
                text.remove(QChar(mark));
            }
        }
        return text;
    }

    void checkEntry(const PoFile &file, int index, QList<Issue> &issues) const override
    {
        const PoEntry &entry = file.entries().at(index);
        for (int form = 0; form < entry.msgstr.size(); ++form) {
            const QString &text = entry.msgstr.at(form);
            if (text.isEmpty()) {
                continue;
            }
            const QMap<char16_t, int> inSource = controls(entry.sourceForForm(form));
            const QMap<char16_t, int> inTranslation = controls(text);
            for (auto it = inTranslation.cbegin(); it != inTranslation.cend(); ++it) {
                const int extra = it.value() - inSource.value(it.key());
                if (extra > 0) {
                    addIssue(issues,
                             *this,
                             index,
                             form,
                             Severity::Warning,
                             i18np("Invisible %2 (%3) that the source does not have.",
                                   "Invisible %2 (%3) that the source does not have, %1 times.",
                                   extra,
                                   controlName(it.key()),
                                   codePoint(it.key())));
                }
            }
            if (!balanced(text)) {
                addIssue(issues, *this, index, form, Severity::Error, i18n("Direction embeddings or isolates are not closed properly."));
            }
        }
    }

private:
    static bool isControl(char16_t c)
    {
        return c == 0x061C || c == 0x200E || c == 0x200F || (c >= 0x202A && c <= 0x202E) || (c >= 0x2066 && c <= 0x2069);
    }

    static QMap<char16_t, int> controls(const QString &text)
    {
        QMap<char16_t, int> result;
        for (const QChar c : text) {
            if (isControl(c.unicode())) {
                ++result[c.unicode()];
            }
        }
        return result;
    }

    static bool balanced(const QString &text)
    {
        int embeddings = 0;
        int isolates = 0;
        for (const QChar c : text) {
            switch (c.unicode()) {
            case 0x202A:
            case 0x202B:
            case 0x202D:
            case 0x202E:
                ++embeddings;
                break;
            case 0x202C:
                if (--embeddings < 0) {
                    return false;
                }
                break;
            case 0x2066:
            case 0x2067:
            case 0x2068:
                ++isolates;
                break;
            case 0x2069:
                if (--isolates < 0) {
                    return false;
                }
                break;
            default:
                break;
            }
        }
        return embeddings == 0 && isolates == 0;
    }

    static QString controlName(char16_t c)
    {
        switch (c) {
        case 0x061C:
            return i18n("Arabic letter mark");
        case 0x200E:
            return i18n("left-to-right mark");
        case 0x200F:
            return i18n("right-to-left mark");
        case 0x202A:
            return i18n("left-to-right embedding");
        case 0x202B:
            return i18n("right-to-left embedding");
        case 0x202C:
            return i18n("pop directional formatting");
        case 0x202D:
            return i18n("left-to-right override");
        case 0x202E:
            return i18n("right-to-left override");
        case 0x2066:
            return i18n("left-to-right isolate");
        case 0x2067:
            return i18n("right-to-left isolate");
        case 0x2068:
            return i18n("first strong isolate");
        default:
            return i18n("pop directional isolate");
        }
    }
};

class ScriptCheck : public Check
{
public:
    QString id() const override
    {
        return u"script-mix"_s;
    }

    QString name() const override
    {
        return i18n("Arabic and Urdu letters");
    }

    QString fixName() const override
    {
        return i18n("Replace Arabic and Urdu Letters");
    }

    QString fix(const PoFile &file, int index, int form) const override
    {
        QString text = file.entries().at(index).msgstr.value(form);
        for (const Rule &rule : rulesFor(file, nullptr)) {
            if (rule.replacement != 0 && rule.alternative == 0) {
                text.replace(QChar(rule.letter), QChar(rule.replacement));
            }
        }
        return text;
    }

    void checkEntry(const PoFile &file, int index, QList<Issue> &issues) const override
    {
        QString languageName;
        const QList<Rule> rules = rulesFor(file, &languageName);
        if (rules.isEmpty()) {
            return;
        }

        const PoEntry &entry = file.entries().at(index);
        for (int form = 0; form < entry.msgstr.size(); ++form) {
            const QString &text = entry.msgstr.at(form);
            for (const Rule &rule : std::as_const(rules)) {
                const qsizetype count = text.count(QChar(rule.letter));
                if (count == 0) {
                    continue;
                }
                QString message;
                if (rule.replacement == 0) {
                    message = i18n("%1 (%2) is not used in %3.", QChar(rule.letter), codePoint(rule.letter), languageName);
                } else {
                    QString suggestion = letter(rule.replacement);
                    if (rule.alternative != 0) {
                        suggestion = i18n("%1 or %2", suggestion, letter(rule.alternative));
                    }
                    message = i18n("%1 (%2) is not used in %3; use %4.", QChar(rule.letter), codePoint(rule.letter), languageName, suggestion);
                }
                if (count > 1) {
                    message += u" "_s + i18n("Found %1 times.", count);
                }
                addIssue(issues, *this, index, form, Severity::Warning, message);
            }
        }
    }

private:
    struct Rule {
        char16_t letter;
        char16_t replacement;
        char16_t alternative;
    };

    static QList<Rule> rulesFor(const PoFile &file, QString *languageName)
    {
        const QString language = languageCode(file.language());
        QList<Rule> rules;
        QString name;
        if (language == u"ur") {
            name = i18n("Urdu");
            rules = {{0x064A, 0x06CC, 0}, {0x0649, 0x06CC, 0}, {0x0643, 0x06A9, 0}, {0x0647, 0x06C1, 0x06BE}, {0x0629, 0x06C3, 0}};
            addDigits(rules, 0x0660, 0x06F0);
        } else if (language == u"fa") {
            name = i18n("Persian");
            rules = {{0x064A, 0x06CC, 0}, {0x0649, 0x06CC, 0}, {0x0643, 0x06A9, 0}};
            addDigits(rules, 0x0660, 0x06F0);
        } else if (language == u"ar") {
            name = i18n("Arabic");
            rules = {{0x06CC, 0x064A, 0x0649},
                     {0x06A9, 0x0643, 0},
                     {0x06C1, 0x0647, 0},
                     {0x06BE, 0x0647, 0},
                     {0x06C3, 0x0629, 0},
                     {0x06D2, 0, 0},
                     {0x0679, 0, 0},
                     {0x0688, 0, 0},
                     {0x0691, 0, 0},
                     {0x06BA, 0, 0}};
            addDigits(rules, 0x06F0, 0x0660);
        }
        if (languageName) {
            *languageName = name;
        }
        return rules;
    }

    static void addDigits(QList<Rule> &rules, char16_t from, char16_t to)
    {
        for (char16_t d = 0; d < 10; ++d) {
            rules.append({char16_t(from + d), char16_t(to + d), 0});
        }
    }

    static QString letter(char16_t c)
    {
        return QString(QChar(c)) + u" ("_s + codePoint(c) + u")"_s;
    }
};

class EdgeWhitespaceCheck : public Check
{
public:
    QString id() const override
    {
        return u"edge-whitespace"_s;
    }

    QString name() const override
    {
        return i18n("Leading and trailing whitespace");
    }

    void checkEntry(const PoFile &file, int index, QList<Issue> &issues) const override
    {
        const PoEntry &entry = file.entries().at(index);
        for (int form = 0; form < entry.msgstr.size(); ++form) {
            const QString &translation = entry.msgstr.at(form);
            if (translation.isEmpty()) {
                continue;
            }
            const QString source = entry.sourceForForm(form);
            compare(issues, index, form, startsWithNewline(source), startsWithNewline(translation), i18n("The source starts with a newline but the translation does not."), i18n("The translation starts with a newline but the source does not."));
            compare(issues, index, form, endsWithNewline(source), endsWithNewline(translation), i18n("The source ends with a newline but the translation does not."), i18n("The translation ends with a newline but the source does not."));
            compare(issues, index, form, startsWithSpace(source), startsWithSpace(translation), i18n("The source starts with a space but the translation does not."), i18n("The translation starts with a space but the source does not."));
            compare(issues, index, form, endsWithSpace(source), endsWithSpace(translation), i18n("The source ends with a space but the translation does not."), i18n("The translation ends with a space but the source does not."));
        }
    }

private:
    static bool isSpace(QChar c)
    {
        return c == u' ' || c == u'\t';
    }

    static bool startsWithNewline(const QString &s)
    {
        return s.startsWith(u'\n');
    }

    static bool endsWithNewline(const QString &s)
    {
        return s.endsWith(u'\n');
    }

    static bool startsWithSpace(const QString &s)
    {
        return !s.isEmpty() && isSpace(s.front());
    }

    static bool endsWithSpace(const QString &s)
    {
        return !s.isEmpty() && isSpace(s.back());
    }

    void compare(QList<Issue> &issues, int index, int form, bool inSource, bool inTranslation, const QString &sourceOnly, const QString &translationOnly) const
    {
        if (inSource && !inTranslation) {
            addIssue(issues, *this, index, form, Severity::Warning, sourceOnly);
        } else if (!inSource && inTranslation) {
            addIssue(issues, *this, index, form, Severity::Warning, translationOnly);
        }
    }
};

class GlossaryCheck : public Check
{
public:
    explicit GlossaryCheck(const Glossary *glossary)
        : m_glossary(glossary)
    {
    }

    QString id() const override
    {
        return u"glossary"_s;
    }

    QString name() const override
    {
        return i18n("Glossary");
    }

    void checkEntry(const PoFile &file, int index, QList<Issue> &issues) const override
    {
        const PoEntry &entry = file.entries().at(index);
        if (entry.isUntranslated()) {
            return;
        }
        QString translation = entry.msgstr.join(u'\n');
        translation.remove(u'&');
        QString source = entry.msgid;
        if (entry.plural) {
            source += u"\n"_s + entry.msgidPlural;
        }
        for (const GlossaryTerm &term : m_glossary->termsIn(source, file.language())) {
            const bool used = std::any_of(term.targets.cbegin(), term.targets.cend(), [&](const QString &target) {
                return translation.contains(target, Qt::CaseInsensitive);
            });
            if (!used) {
                addIssue(issues, *this, index, -1, Severity::Warning, i18n("“%1” is translated as %2 in the glossary.", term.source, term.targets.join(u" / "_s)));
            }
        }
    }

private:
    const Glossary *m_glossary;
};
}

void Check::checkFile(const PoFile &, QList<Issue> &) const
{
}

QString Check::fixName() const
{
    return {};
}

QString Check::fix(const PoFile &file, int index, int form) const
{
    return file.entries().at(index).msgstr.value(form);
}

int applyFix(PoFile &file, const Check &check)
{
    int changed = 0;
    const int count = int(file.entries().size());
    for (int i = 0; i < count; ++i) {
        const PoEntry &entry = file.entries().at(i);
        if (entry.isHeader() || entry.obsolete) {
            continue;
        }
        const int forms = int(entry.msgstr.size());
        for (int form = 0; form < forms; ++form) {
            if (file.entries().at(i).msgstr.at(form).isEmpty()) {
                continue;
            }
            if (file.setTranslation(i, form, check.fix(file, i, form))) {
                ++changed;
            }
        }
    }
    return changed;
}

CheckList defaultChecks(const Glossary *glossary)
{
    CheckList checks;
    checks.push_back(std::make_unique<PlaceholderCheck>());
    checks.push_back(std::make_unique<PluralCheck>());
    checks.push_back(std::make_unique<BidiCheck>());
    checks.push_back(std::make_unique<ScriptCheck>());
    checks.push_back(std::make_unique<EdgeWhitespaceCheck>());
    if (glossary && !glossary->isEmpty()) {
        checks.push_back(std::make_unique<GlossaryCheck>(glossary));
    }
    return checks;
}

QList<Issue> runChecks(const PoFile &file, const CheckList &checks)
{
    QList<Issue> issues;
    for (const auto &check : checks) {
        check->checkFile(file, issues);
    }
    const QList<PoEntry> &entries = file.entries();
    for (int i = 0; i < entries.size(); ++i) {
        if (entries.at(i).isHeader() || entries.at(i).obsolete) {
            continue;
        }
        for (const auto &check : checks) {
            check->checkEntry(file, i, issues);
        }
    }
    std::stable_sort(issues.begin(), issues.end(), [](const Issue &a, const Issue &b) {
        return a.entry < b.entry;
    });
    return issues;
}
