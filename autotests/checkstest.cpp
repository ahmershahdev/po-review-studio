#include "checks.h"

#include <QTest>

using namespace Qt::Literals::StringLiterals;

namespace
{
QByteArray header(const QByteArray &language, const QByteArray &pluralForms = "nplurals=2; plural=(n != 1);")
{
    QByteArray result = "msgid \"\"\nmsgstr \"\"\n\"Content-Type: text/plain; charset=UTF-8\\n\"\n\"Language: " + language + "\\n\"\n";
    if (!pluralForms.isEmpty()) {
        result += "\"Plural-Forms: " + pluralForms + "\\n\"\n";
    }
    return result + "\n";
}

QList<Issue> check(const QByteArray &data, const QString &checkId)
{
    PoFile file;
    if (!file.parse(data)) {
        qWarning() << file.errorString();
        return {};
    }
    QList<Issue> result;
    for (const Issue &issue : runChecks(file, defaultChecks())) {
        if (issue.checkId == checkId) {
            result.append(issue);
        }
    }
    return result;
}
}

class ChecksTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void sampleFile()
    {
        PoFile file;
        QVERIFY(file.load(QFINDTESTDATA("data/sample_ur.po")));
        const QList<Issue> issues = runChecks(file, defaultChecks());

        QStringList found;
        for (const Issue &issue : issues) {
            found.append(QString::number(issue.entry) + u':' + issue.checkId);
        }
        const QStringList expected{u"2:placeholders"_s, u"4:bidi-marks"_s, u"5:script-mix"_s, u"6:edge-whitespace"_s};
        QCOMPARE(found, expected);
    }

    void qtPlaceholders()
    {
        const QList<Issue> issues = check(header("ur") + "#, kde-format\nmsgid \"%1 of %2\"\nmsgstr \"%2 میں سے %3\"\n", u"placeholders"_s);
        QCOMPARE(issues.size(), 2);
        QVERIFY(issues.at(0).message.contains(u"%1"_s));
        QVERIFY(issues.at(1).message.contains(u"%3"_s));
        QCOMPARE(issues.at(0).severity, Severity::Error);
    }

    void qtPlaceholderReorderAndLocalized()
    {
        QVERIFY(check(header("ur") + "msgid \"%1 of %2\"\nmsgstr \"%2 میں سے %L1\"\n", u"placeholders"_s).isEmpty());
    }

    void printfPlaceholders()
    {
        const QByteArray entry = "#, c-format\nmsgid \"%s has %d items (100%%)\"\nmsgstr \"%s میں %ld آئٹمز\"\n";
        const QList<Issue> issues = check(header("ur") + entry, u"placeholders"_s);
        QCOMPARE(issues.size(), 2);
        QVERIFY(issues.at(0).message.contains(u"%d"_s));
        QVERIFY(issues.at(1).message.contains(u"%ld"_s));
    }

    void printfIgnoredWithoutFlag()
    {
        QVERIFY(check(header("ur") + "msgid \"%s\"\nmsgstr \"x\"\n", u"placeholders"_s).isEmpty());
    }

    void pythonBracePlaceholders()
    {
        const QByteArray entry = "#, python-brace-format\nmsgid \"{name} has {{literal}}\"\nmsgstr \"{nam}\"\n";
        QCOMPARE(check(header("ur") + entry, u"placeholders"_s).size(), 2);
    }

    void pythonPlaceholders()
    {
        const QByteArray entry = "#, python-format\nmsgid \"%(name)s has %d\"\nmsgstr \"%(nam)s %d\"\n";
        const QList<Issue> issues = check(header("ur") + entry, u"placeholders"_s);
        QCOMPARE(issues.size(), 2);
        QVERIFY(issues.at(0).message.contains(u"%(name)s"_s));
        QVERIFY(issues.at(1).message.contains(u"%(nam)s"_s));
    }

    void pluralExtraPlaceholder()
    {
        const QByteArray entry = "msgid \"%1 file\"\nmsgid_plural \"%1 files\"\nmsgstr[0] \"%1 فائل\"\nmsgstr[1] \"%1 فائلیں %2\"\n";
        const QList<Issue> issues = check(header("ur") + entry, u"placeholders"_s);
        QCOMPARE(issues.size(), 1);
        QCOMPARE(issues.at(0).form, 1);
        QCOMPARE(issues.at(0).message, u"Not in the source: %2"_s);
    }

    void pluralUntranslatedIsSkipped()
    {
        const QByteArray entry = "msgid \"a\"\nmsgid_plural \"as\"\nmsgstr[0] \"\"\nmsgstr[1] \"\"\n";
        QVERIFY(check(header("ur") + entry, u"plural-forms"_s).isEmpty());
    }

    void directionControls_data()
    {
        QTest::addColumn<QString>("translation");
        QTest::addColumn<QString>("name");
        QTest::addColumn<bool>("unbalanced");

        const auto text = [](std::initializer_list<char16_t> chars) {
            QString result = u"x"_s;
            for (const char16_t c : chars) {
                result.append(QChar(c));
            }
            return result;
        };
        QTest::newRow("ALM") << text({0x061C}) << u"Arabic letter mark"_s << false;
        QTest::newRow("LRM") << text({0x200E}) << u"left-to-right mark"_s << false;
        QTest::newRow("RLM") << text({0x200F}) << u"right-to-left mark"_s << false;
        QTest::newRow("LRE") << text({0x202A, u'y', 0x202C}) << u"left-to-right embedding"_s << false;
        QTest::newRow("RLE open") << text({0x202B}) << u"right-to-left embedding"_s << true;
        QTest::newRow("LRO") << text({0x202D, 0x202C}) << u"left-to-right override"_s << false;
        QTest::newRow("RLO") << text({0x202E, 0x202C}) << u"right-to-left override"_s << false;
        QTest::newRow("PDF alone") << text({0x202C}) << u"pop directional formatting"_s << true;
        QTest::newRow("LRI") << text({0x2066, 0x2069}) << u"left-to-right isolate"_s << false;
        QTest::newRow("RLI") << text({0x2067, 0x2069}) << u"right-to-left isolate"_s << false;
        QTest::newRow("FSI") << text({0x2068, 0x2069}) << u"first strong isolate"_s << false;
        QTest::newRow("PDI alone") << text({0x2069}) << u"pop directional isolate"_s << true;
    }

    void directionControls()
    {
        QFETCH(QString, translation);
        QFETCH(QString, name);
        QFETCH(bool, unbalanced);

        const QList<Issue> issues = check(header("ur") + "msgid \"x\"\nmsgstr \"" + translation.toUtf8() + "\"\n", u"bidi-marks"_s);
        bool named = false;
        bool error = false;
        for (const Issue &issue : issues) {
            named = named || issue.message.contains(name);
            error = error || issue.severity == Severity::Error;
        }
        QVERIFY(named);
        QCOMPARE(error, unbalanced);
    }

    void persianLetters()
    {
        const QList<Issue> issues = check(header("fa") + "msgid \"x\"\nmsgstr \"\xD9\x83\xD9\xA1\"\n", u"script-mix"_s);
        QCOMPARE(issues.size(), 2);
        QVERIFY(issues.at(0).message.contains(u"Persian"_s));
    }

    void pluralMayDropNumberInOneForm()
    {
        const QByteArray entry = "msgid \"%1 file\"\nmsgid_plural \"%1 files\"\nmsgstr[0] \"ایک فائل\"\nmsgstr[1] \"%1 فائلیں\"\n";
        QVERIFY(check(header("ur") + entry, u"placeholders"_s).isEmpty());
    }

    void pluralMissingEverywhere()
    {
        const QByteArray entry = "msgid \"%1 file\"\nmsgid_plural \"%1 files\"\nmsgstr[0] \"فائل\"\nmsgstr[1] \"فائلیں\"\n";
        const QList<Issue> issues = check(header("ur") + entry, u"placeholders"_s);
        QCOMPARE(issues.size(), 1);
        QCOMPARE(issues.at(0).form, -1);
    }

    void untranslatedIsSkipped()
    {
        QVERIFY(check(header("ur") + "msgid \"%1\"\nmsgstr \"\"\n", u"placeholders"_s).isEmpty());
    }

    void pluralFormCount()
    {
        const QByteArray entry = "msgid \"a\"\nmsgid_plural \"b\"\nmsgstr[0] \"x\"\nmsgstr[1] \"y\"\nmsgstr[2] \"z\"\n";
        const QList<Issue> issues = check(header("ur") + entry, u"plural-forms"_s);
        QCOMPARE(issues.size(), 1);
        QVERIFY(issues.at(0).message.contains(u'2'));
        QVERIFY(issues.at(0).message.contains(u'3'));
    }

    void pluralEmptyForm()
    {
        const QByteArray entry = "msgid \"a\"\nmsgid_plural \"b\"\nmsgstr[0] \"x\"\nmsgstr[1] \"\"\n";
        const QList<Issue> issues = check(header("ur") + entry, u"plural-forms"_s);
        QCOMPARE(issues.size(), 1);
        QCOMPARE(issues.at(0).form, 1);
        QCOMPARE(issues.at(0).severity, Severity::Warning);
    }

    void pluralWithoutHeader()
    {
        const QByteArray first = "msgid \"a\"\nmsgid_plural \"b\"\nmsgstr[0] \"x\"\nmsgstr[1] \"y\"\n\n";
        const QByteArray second = "msgid \"c\"\nmsgid_plural \"d\"\nmsgstr[0] \"x\"\nmsgstr[1] \"y\"\n";
        QCOMPARE(check(header("ur", {}) + first + second, u"plural-forms"_s).size(), 1);
    }

    void pluralFormsWithoutMsgidPlural()
    {
        QCOMPARE(check(header("ur") + "msgid \"a\"\nmsgstr[0] \"x\"\nmsgstr[1] \"y\"\n", u"plural-forms"_s).size(), 1);
    }

    void strayDirectionMark()
    {
        const QList<Issue> issues = check(header("ur") + "msgid \"Save\"\nmsgstr \"\xE2\x80\x8F\xD9\x85\xD8\xAD\xD9\x81\xD9\x88\xD8\xB8\xE2\x80\x8F\"\n", u"bidi-marks"_s);
        QCOMPARE(issues.size(), 1);
        QVERIFY(issues.at(0).message.contains(u"U+200F"_s));
        QVERIFY(issues.at(0).message.endsWith(u"2 times."_s));
    }

    void directionMarkFromSourceIsFine()
    {
        QVERIFY(check(header("ur") + "msgid \"a\xE2\x80\x8F\"\nmsgstr \"b\xE2\x80\x8F\"\n", u"bidi-marks"_s).isEmpty());
    }

    void unbalancedIsolate()
    {
        const QList<Issue> issues = check(header("ur") + "msgid \"a\xE2\x81\xA7x\xE2\x81\xA9\"\nmsgstr \"b\xE2\x81\xA7x\"\n", u"bidi-marks"_s);
        QCOMPARE(issues.size(), 1);
        QCOMPARE(issues.at(0).severity, Severity::Error);
    }

    void zeroWidthNonJoinerIsFine()
    {
        QVERIFY(check(header("ur") + "msgid \"a\"\nmsgstr \"\xDB\x8C\xE2\x80\x8C\xDB\x8C\"\n", u"bidi-marks"_s).isEmpty());
    }

    void arabicLettersInUrdu()
    {
        const QList<Issue> issues = check(header("ur_PK") + "msgid \"a\"\nmsgstr \"\xD9\x83\xD9\x8A\xD9\x8A \xD9\xA3\"\n", u"script-mix"_s);
        QCOMPARE(issues.size(), 3);
        QVERIFY(issues.at(0).message.contains(u"U+06CC"_s));
        QVERIFY(issues.at(0).message.contains(u"Found 2"_s));
        QVERIFY(issues.at(1).message.contains(u"U+06A9"_s));
        QVERIFY(issues.at(2).message.contains(u"U+06F3"_s));
    }

    void urduLettersInArabic()
    {
        const QList<Issue> issues = check(header("ar") + "msgid \"a\"\nmsgstr \"\xDB\x8C \xD9\xB9\"\n", u"script-mix"_s);
        QCOMPARE(issues.size(), 2);
        QVERIFY(issues.at(0).message.contains(u"U+064A"_s));
        QVERIFY(issues.at(1).message.contains(u"U+0679"_s));
    }

    void urduTextIsClean()
    {
        QVERIFY(check(header("ur") + "msgid \"Book\"\nmsgstr \"\xDA\xA9\xD8\xAA\xD8\xA7\xD8\xA8\"\n", u"script-mix"_s).isEmpty());
    }

    void otherLanguagesAreSkipped()
    {
        QVERIFY(check(header("de") + "msgid \"a\"\nmsgstr \"\xD9\x83\"\n", u"script-mix"_s).isEmpty());
    }

    void edgeWhitespace()
    {
        const QList<Issue> issues = check(header("ur") + "msgid \"\\nName: \"\nmsgstr \"Name:\\n\"\n", u"edge-whitespace"_s);
        QCOMPARE(issues.size(), 3);
    }

    void fixLetters()
    {
        PoFile file;
        QVERIFY(file.parse(header("ur") + "msgid \"a\"\nmsgstr \"\xD9\x83\xD9\x8A\xD9\x87 \xD9\xA3\"\n\nmsgid \"b\"\nmsgstr \"\xDA\xA9\"\n"));
        const CheckList checks = defaultChecks();
        const Check &script = *checks.at(3);
        QCOMPARE(script.id(), u"script-mix"_s);
        QCOMPARE(applyFix(file, script), 1);
        QCOMPARE(file.entries().at(1).msgstr.at(0), u"کیه ۳"_s);
        QVERIFY(!file.entries().at(2).modified);
    }

    void fixDirectionMarks()
    {
        PoFile file;
        QVERIFY(file.parse(header("ur") + "msgid \"a\xE2\x80\x8F\"\nmsgstr \"\xE2\x80\x8E\xE2\x80\x8F" "b\xE2\x80\x8E\xE2\x81\xA7\xE2\x81\xA9\"\n"));
        const CheckList checks = defaultChecks();
        const Check &bidi = *checks.at(2);
        QCOMPARE(bidi.id(), u"bidi-marks"_s);
        QCOMPARE(applyFix(file, bidi), 1);
        QCOMPARE(file.entries().at(1).msgstr.at(0), u"‏b⁧⁩"_s);
    }

    void checksWithoutFix()
    {
        const CheckList checks = defaultChecks();
        QVERIFY(checks.at(0)->fixName().isEmpty());
        QVERIFY(!checks.at(2)->fixName().isEmpty());
        QVERIFY(!checks.at(3)->fixName().isEmpty());

        PoFile file;
        QVERIFY(file.parse(header("ur") + "msgid \"%1\"\nmsgstr \"x\"\n"));
        QCOMPARE(applyFix(file, *checks.at(0)), 0);
        QVERIFY(!file.isModified());
    }

    void headerAndObsoleteAreSkipped()
    {
        const QByteArray data = header("ur") + "#~ msgid \"%1\"\n#~ msgstr \"\xD9\x83\"\n";
        PoFile file;
        QVERIFY(file.parse(data));
        QVERIFY(runChecks(file, defaultChecks()).isEmpty());
    }
};

QTEST_GUILESS_MAIN(ChecksTest)

#include "checkstest.moc"
