#include "pofile.h"

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::Literals::StringLiterals;

class PoFileTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void loadSample()
    {
        PoFile file;
        QVERIFY2(file.load(QFINDTESTDATA("data/sample_ur.po")), qPrintable(file.errorString()));
        QCOMPARE(file.entries().size(), 10);
        QCOMPARE(file.language(), u"ur"_s);
        QCOMPARE(file.pluralFormCount(), 2);
        QVERIFY(file.entries().at(0).isHeader());

        const PoEntry &first = file.entries().at(1);
        QVERIFY(first.hasContext);
        QCOMPARE(first.msgctxt, u"@title:window"_s);
        QCOMPARE(first.msgid, u"Open %1"_s);
        QCOMPARE(first.extractedComments, QStringList{u"Window title"_s});
        QCOMPARE(first.references, QStringList{u"main.cpp:10"_s});
        QVERIFY(first.hasFlag(u"kde-format"));
        QCOMPARE(first.line, 11);

        const PoEntry &plural = file.entries().at(3);
        QVERIFY(plural.plural);
        QCOMPARE(plural.msgidPlural, u"%1 files"_s);
        QCOMPARE(plural.msgstr.size(), 2);

        QVERIFY(file.entries().at(7).isFuzzy());
        QVERIFY(file.entries().at(8).isUntranslated());
        QVERIFY(file.entries().at(9).obsolete);
        QCOMPARE(file.entries().at(9).msgid, u"Old string"_s);
    }

    void multilineAndEscapes()
    {
        PoFile file;
        QVERIFY(file.parse("msgid \"\"\n\"Line one\\n\"\n\"Say \\\"hi\\\"\\t\\\\\"\nmsgstr \"x\"\n"));
        QCOMPARE(file.entries().size(), 1);
        QCOMPARE(file.entries().at(0).msgid, u"Line one\nSay \"hi\"\t\\"_s);
    }

    void crlfAndBom()
    {
        PoFile file;
        QVERIFY(file.parse("\xEF\xBB\xBFmsgid \"a\"\r\nmsgstr \"b\"\r\n"));
        QCOMPARE(file.entries().at(0).msgid, u"a"_s);
        QCOMPARE(file.entries().at(0).msgstr.at(0), u"b"_s);
    }

    void entriesWithoutBlankLines()
    {
        PoFile file;
        QVERIFY(file.parse("msgid \"a\"\nmsgstr \"1\"\nmsgid \"b\"\nmsgstr \"2\"\n"));
        QCOMPARE(file.entries().size(), 2);
        QCOMPARE(file.entries().at(1).msgstr.at(0), u"2"_s);
    }

    void errors_data()
    {
        QTest::addColumn<QByteArray>("data");
        QTest::addColumn<QString>("line");

        QTest::newRow("unknown keyword") << QByteArray("msgid \"a\"\nmsgfoo \"b\"\n") << u"Line 2:"_s;
        QTest::newRow("no msgstr") << QByteArray("msgid \"a\"\n\nmsgid \"b\"\nmsgstr \"\"\n") << u"Line 2:"_s;
        QTest::newRow("bad escape") << QByteArray("msgid \"a\\q\"\nmsgstr \"\"\n") << u"Line 1:"_s;
        QTest::newRow("unterminated") << QByteArray("msgid \"a\nmsgstr \"\"\n") << u"Line 1:"_s;
        QTest::newRow("orphan string") << QByteArray("\"a\"\n") << u"Line 1:"_s;
        QTest::newRow("msgstr first") << QByteArray("msgstr \"a\"\n") << u"Line 1:"_s;
        QTest::newRow("bad plural index") << QByteArray("msgid \"a\"\nmsgid_plural \"b\"\nmsgstr[x] \"\"\n") << u"Line 3:"_s;
        QTest::newRow("missing msgstr at end") << QByteArray("msgid \"a\"\n") << u"Line 2:"_s;
        QTest::newRow("missing msgstr without newline") << QByteArray("msgid \"a\"") << u"Line 1:"_s;
        QTest::newRow("inner quote") << QByteArray("msgid \"a\"b\"\nmsgstr \"\"\n") << u"Line 1:"_s;
        QTest::newRow("trailing backslash") << QByteArray("msgid \"a\\\"\nmsgstr \"\"\n") << u"Line 1:"_s;
        QTest::newRow("bad continuation") << QByteArray("msgid \"\"\n\"a\\q\"\nmsgstr \"\"\n") << u"Line 2:"_s;
        QTest::newRow("keyword only") << QByteArray("msgid \"a\"\nmsgstr\n") << u"Line 2:"_s;
        QTest::newRow("msgid twice") << QByteArray("msgid \"a\"\nmsgid \"b\"\nmsgstr \"\"\n") << u"Line 2:"_s;
        QTest::newRow("comment after msgid") << QByteArray("msgid \"a\"\n# c\nmsgstr \"\"\n") << u"Line 2:"_s;
        QTest::newRow("duplicate msgctxt") << QByteArray("msgctxt \"a\"\nmsgctxt \"b\"\nmsgid \"c\"\nmsgstr \"\"\n") << u"Line 2:"_s;
        QTest::newRow("bad msgctxt") << QByteArray("msgctxt a\nmsgid \"c\"\nmsgstr \"\"\n") << u"Line 1:"_s;
        QTest::newRow("stray msgid_plural") << QByteArray("msgid_plural \"a\"\n") << u"Line 1:"_s;
        QTest::newRow("bad msgid_plural") << QByteArray("msgid \"a\"\nmsgid_plural b\nmsgstr[0] \"\"\n") << u"Line 2:"_s;
        QTest::newRow("bad msgstr") << QByteArray("msgid \"a\"\nmsgstr b\n") << u"Line 2:"_s;
    }

    void errors()
    {
        QFETCH(QByteArray, data);
        QFETCH(QString, line);

        PoFile file;
        QVERIFY(!file.parse(data));
        QVERIFY2(file.errorString().startsWith(line), qPrintable(file.errorString()));
        QVERIFY(file.entries().isEmpty());
    }

    void rejectsOtherCharsets()
    {
        PoFile file;
        QVERIFY(!file.parse("msgid \"\"\nmsgstr \"Content-Type: text/plain; charset=ISO-8859-1\\n\"\n"));
        QVERIFY(file.errorString().contains(u"ISO-8859-1"_s));
    }

    void acceptsTemplateCharset()
    {
        PoFile file;
        QVERIFY(file.parse("msgid \"\"\nmsgstr \"Content-Type: text/plain; charset=CHARSET\\n\"\n"));
        QCOMPARE(file.pluralFormCount(), -1);
    }

    void missingFile()
    {
        PoFile file;
        QVERIFY(!file.load(u"does-not-exist.po"_s));
        QVERIFY(!file.errorString().isEmpty());
    }

    void roundTripUnchanged_data()
    {
        QTest::addColumn<QByteArray>("data");

        QFile sample(QFINDTESTDATA("data/sample_ur.po"));
        QVERIFY(sample.open(QIODevice::ReadOnly));
        QTest::newRow("sample") << sample.readAll();
        QTest::newRow("crlf and bom") << QByteArray("\xEF\xBB\xBFmsgid \"a\"\r\nmsgstr \"b\"\r\n");
        QTest::newRow("no final newline") << QByteArray("msgid \"a\"\nmsgstr \"b\"");
        QTest::newRow("extra blank lines") << QByteArray("\n\nmsgid \"a\"\nmsgstr \"b\"\n\n\n# trailing comment\n");
        QTest::newRow("odd wrapping") << QByteArray("msgid \"a\"\nmsgstr \"\"\n\"b\"   \n  \"c\"\n");
    }

    void roundTripUnchanged()
    {
        QFETCH(QByteArray, data);

        PoFile file;
        QVERIFY2(file.parse(data), qPrintable(file.errorString()));
        QCOMPARE(file.serialize(), data);
        QVERIFY(!file.isModified());
    }

    void editTranslation()
    {
        PoFile file;
        QVERIFY(file.parse("#: a.cpp:1\nmsgid \"Open\"\nmsgstr \"\"\n\"old\"\n\nmsgid \"Next\"\nmsgstr \"x\"\n"));
        QVERIFY(file.setTranslation(0, 0, u"Say \"hi\"\t"_s));
        QVERIFY(file.isModified());
        QCOMPARE(file.serialize(), QByteArray("#: a.cpp:1\nmsgid \"Open\"\nmsgstr \"Say \\\"hi\\\"\\t\"\n\nmsgid \"Next\"\nmsgstr \"x\"\n"));
        QVERIFY(!file.setTranslation(1, 0, u"x"_s));
    }

    void editKeepsCrlfAndBom()
    {
        PoFile file;
        QVERIFY(file.parse("\xEF\xBB\xBFmsgid \"a\"\r\nmsgstr \"b\"\r\n"));
        QVERIFY(file.setTranslation(0, 0, u"Line one\nLine two"_s));
        QCOMPARE(file.serialize(), QByteArray("\xEF\xBB\xBFmsgid \"a\"\r\nmsgstr \"\"\r\n\"Line one\\n\"\r\n\"Line two\"\r\n"));
    }

    void editWrapsLongLines()
    {
        PoFile file;
        QVERIFY(file.parse("msgid \"a\"\nmsgstr \"\"\n"));
        QVERIFY(file.setTranslation(0, 0, u"word "_s.repeated(20)));
        const QByteArray expected = "msgid \"a\"\nmsgstr \"\"\n\"" + QByteArray("word ").repeated(15) + "\"\n\"" + QByteArray("word ").repeated(5) + "\"\n";
        QCOMPARE(file.serialize(), expected);
    }

    void editPlural()
    {
        PoFile file;
        QVERIFY(file.parse("msgid \"%1 file\"\nmsgid_plural \"%1 files\"\nmsgstr[0] \"\"\nmsgstr[1] \"\"\n"));
        QVERIFY(file.setTranslation(0, 1, u"%1 فائلیں"_s));
        QCOMPARE(file.serialize(), u"msgid \"%1 file\"\nmsgid_plural \"%1 files\"\nmsgstr[0] \"\"\nmsgstr[1] \"%1 فائلیں\"\n"_s.toUtf8());
    }

    void rejectsInvalidEdits()
    {
        PoFile file;
        QVERIFY(file.parse("msgid \"\"\nmsgstr \"Language: ur\\n\"\n\nmsgid \"a\"\nmsgstr \"b\"\n\n#~ msgid \"c\"\n#~ msgstr \"d\"\n"));
        QVERIFY(!file.setTranslation(0, 0, u"x"_s));
        QVERIFY(!file.setTranslation(1, 1, u"x"_s));
        QVERIFY(!file.setTranslation(2, 0, u"x"_s));
        QVERIFY(!file.isModified());
    }

    void fuzzy_data()
    {
        QTest::addColumn<QByteArray>("input");
        QTest::addColumn<bool>("fuzzy");
        QTest::addColumn<QByteArray>("expected");

        QTest::newRow("add to existing flags") << QByteArray("#, kde-format\nmsgid \"a\"\nmsgstr \"b\"\n") << true
                                               << QByteArray("#, fuzzy, kde-format\nmsgid \"a\"\nmsgstr \"b\"\n");
        QTest::newRow("add new flags line") << QByteArray("#: a.cpp:1\n#| msgid \"old\"\nmsgid \"a\"\nmsgstr \"b\"\n") << true
                                            << QByteArray("#: a.cpp:1\n#, fuzzy\n#| msgid \"old\"\nmsgid \"a\"\nmsgstr \"b\"\n");
        QTest::newRow("remove one flag") << QByteArray("#, fuzzy, kde-format\nmsgid \"a\"\nmsgstr \"b\"\n") << false
                                         << QByteArray("#, kde-format\nmsgid \"a\"\nmsgstr \"b\"\n");
        QTest::newRow("remove only flag") << QByteArray("#. note\n#, fuzzy\nmsgctxt \"c\"\nmsgid \"a\"\nmsgstr \"b\"\n") << false
                                          << QByteArray("#. note\nmsgctxt \"c\"\nmsgid \"a\"\nmsgstr \"b\"\n");
    }

    void fuzzy()
    {
        QFETCH(QByteArray, input);
        QFETCH(bool, fuzzy);
        QFETCH(QByteArray, expected);

        PoFile file;
        QVERIFY(file.parse(input));
        QVERIFY(file.setFuzzy(0, fuzzy));
        QCOMPARE(file.entries().at(0).isFuzzy(), fuzzy);
        QCOMPARE(file.serialize(), expected);
        QVERIFY(!file.setFuzzy(0, fuzzy));
    }

    void saveWritesFile()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(u"out.po"_s);

        PoFile file;
        QVERIFY(file.parse("msgid \"a\"\nmsgstr \"b\"\n"));
        QVERIFY(file.setTranslation(0, 0, u"c"_s));
        QVERIFY2(file.save(path), qPrintable(file.errorString()));
        QVERIFY(!file.isModified());
        QCOMPARE(file.fileName(), path);

        PoFile reloaded;
        QVERIFY(reloaded.load(path));
        QCOMPARE(reloaded.entries().at(0).msgstr.at(0), u"c"_s);
    }

    void saveFailureKeepsState()
    {
        QTemporaryDir dir;
        PoFile file;
        QVERIFY(file.parse("msgid \"a\"\nmsgstr \"b\"\n"));
        QVERIFY(file.setTranslation(0, 0, u"c"_s));
        QVERIFY(!file.save(dir.filePath(u"missing/out.po"_s)));
        QVERIFY(!file.errorString().isEmpty());
        QVERIFY(file.isModified());
        QVERIFY(file.fileName().isEmpty());
    }

    void allEscapes()
    {
        const QByteArray data = "msgid \"a\\\\b\\r\\a\\b\\f\\v\"\nmsgstr \"\"\n";
        PoFile file;
        QVERIFY(file.parse(data));
        const QString text = u"a\\b\r"_s + QChar(0x07) + QChar(0x08) + QChar(0x0C) + QChar(0x0B);
        QCOMPARE(file.entries().at(0).msgid, text);
        QVERIFY(file.setTranslation(0, 0, text));
        QCOMPARE(file.serialize(), QByteArray("msgid \"a\\\\b\\r\\a\\b\\f\\v\"\nmsgstr \"a\\\\b\\r\\a\\b\\f\\v\"\n"));
    }

    void continuationLinesAndObsoleteEntries()
    {
        const QByteArray data =
            "msgctxt \"\"\n\"ctx\"\nmsgid \"\"\n\"one \"\n\"two\"\nmsgid_plural \"\"\n\"many\"\nmsgstr[0] \"a\"\nmsgstr[1] \"b\"\n"
            "# after\nmsgid \"x\"\nmsgstr \"y\"\n\n"
            "#~ #, fuzzy\n#~| msgid \"old\"\n#~ msgid \"gone\"\n#~ msgstr \"z\"\n#~\n"
            "#~| msgid \"older\"\n#~ msgid \"gone2\"\n#~ msgstr \"w\"\n";
        PoFile file;
        QVERIFY2(file.parse(data), qPrintable(file.errorString()));
        const QList<PoEntry> &entries = file.entries();
        QCOMPARE(entries.size(), 4);
        QCOMPARE(entries.at(0).msgctxt, u"ctx"_s);
        QCOMPARE(entries.at(0).msgid, u"one two"_s);
        QCOMPARE(entries.at(0).msgidPlural, u"many"_s);
        QCOMPARE(entries.at(1).translatorComments, QStringList{u"after"_s});
        QVERIFY(entries.at(2).obsolete);
        QVERIFY(entries.at(2).isFuzzy());
        QCOMPARE(entries.at(2).previous, QStringList{u"msgid \"old\""_s});
        QVERIFY(entries.at(3).obsolete);
        QCOMPARE(entries.at(3).previous, QStringList{u"msgid \"older\""_s});
        QCOMPARE(entries.at(3).msgid, u"gone2"_s);
        QCOMPARE(file.serialize(), data);
    }

    void wrapDoesNotSplitEscapes()
    {
        PoFile file;
        QVERIFY(file.parse("msgid \"a\"\nmsgstr \"\"\n"));
        QVERIFY(file.setTranslation(0, 0, QString(76, u'x') + u"\n"_s));
        QCOMPARE(file.serialize(), "msgid \"a\"\nmsgstr \"\"\n\"" + QByteArray(76, 'x') + "\"\n\"\\n\"\n");
    }

    void editAddsMissingPluralForms()
    {
        PoFile file;
        QVERIFY(file.parse("msgid \"a\"\nmsgid_plural \"as\"\nmsgstr[0] \"b\""));
        QVERIFY(file.setTranslation(0, 2, u"d"_s));
        QCOMPARE(file.serialize(), QByteArray("msgid \"a\"\nmsgid_plural \"as\"\nmsgstr[0] \"b\"\nmsgstr[1] \"\"\nmsgstr[2] \"d\""));
    }
};

QTEST_GUILESS_MAIN(PoFileTest)

#include "pofiletest.moc"
