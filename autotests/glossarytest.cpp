#include "checks.h"
#include "glossary.h"

#include <QTemporaryDir>
#include <QTest>

using namespace Qt::Literals::StringLiterals;

class GlossaryTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void load()
    {
        Glossary glossary;
        QVERIFY2(glossary.load(QFINDTESTDATA("data/glossary.tbx")), qPrintable(glossary.errorString()));
        QCOMPARE(glossary.size(), 3);
        QCOMPARE(glossary.sourceLanguage(), u"en"_s);
        QCOMPARE(glossary.fileName(), QFINDTESTDATA("data/glossary.tbx"));
    }

    void termsIn_data()
    {
        QTest::addColumn<QString>("text");
        QTest::addColumn<QString>("language");
        QTest::addColumn<QString>("source");
        QTest::addColumn<QStringList>("targets");

        QTest::newRow("plural form") << u"Open %1 files"_s << u"ur"_s << u"file"_s << QStringList{u"فائل"_s};
        QTest::newRow("accelerator and region") << u"&Settings"_s << u"ur_PK"_s << u"Settings"_s << QStringList{u"ترتیبات"_s, u"سیٹنگز"_s};
        QTest::newRow("case") << u"FILE"_s << u"ur"_s << u"file"_s << QStringList{u"فائل"_s};
        QTest::newRow("inside a word") << u"Profile"_s << u"ur"_s << QString() << QStringList();
        QTest::newRow("no target language") << u"Close"_s << u"ur"_s << QString() << QStringList();
        QTest::newRow("other language") << u"Close"_s << u"de"_s << u"Close"_s << QStringList{u"Schließen"_s};
        QTest::newRow("source only entry") << u"Open"_s << u"ur"_s << QString() << QStringList();
    }

    void termsIn()
    {
        QFETCH(QString, text);
        QFETCH(QString, language);
        QFETCH(QString, source);
        QFETCH(QStringList, targets);

        Glossary glossary;
        QVERIFY(glossary.load(QFINDTESTDATA("data/glossary.tbx")));
        const QList<GlossaryTerm> terms = glossary.termsIn(text, language);
        if (source.isEmpty()) {
            QVERIFY(terms.isEmpty());
            return;
        }
        QCOMPARE(terms.size(), 1);
        QCOMPARE(terms.at(0).source, source);
        QCOMPARE(terms.at(0).targets, targets);
    }

    void errors()
    {
        Glossary glossary;
        QVERIFY(!glossary.load(u"does-not-exist.tbx"_s));
        QVERIFY(!glossary.errorString().isEmpty());

        QTemporaryDir dir;
        const QString path = dir.filePath(u"broken.tbx"_s);
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("<martif><text><body><termEntry></body></martif>");
        file.close();
        QVERIFY(!glossary.load(path));
        QVERIFY(glossary.errorString().startsWith(u"Line 1:"_s));
        QVERIFY(glossary.isEmpty());
    }

    void check()
    {
        Glossary glossary;
        QVERIFY(glossary.load(QFINDTESTDATA("data/glossary.tbx")));
        QCOMPARE(defaultChecks().size(), size_t(5));
        const CheckList checks = defaultChecks(&glossary);
        QCOMPARE(checks.size(), size_t(6));

        PoFile file;
        QVERIFY(file.parse(u"msgid \"\"\nmsgstr \"Language: ur\\n\"\n\n"
                           "msgid \"Open file\"\nmsgstr \"دستاویز کھولیں\"\n\n"
                           "msgid \"Save file\"\nmsgstr \"فائل محفوظ کریں\"\n\n"
                           "msgid \"%1 file\"\nmsgid_plural \"%1 files\"\nmsgstr[0] \"ایک دستاویز\"\nmsgstr[1] \"%1 فائلیں\"\n\n"
                           "msgid \"Delete file\"\nmsgstr \"\"\n"_s.toUtf8()));
        QList<Issue> issues;
        for (const Issue &issue : runChecks(file, checks)) {
            if (issue.checkId == u"glossary") {
                issues.append(issue);
            }
        }
        QCOMPARE(issues.size(), 1);
        QCOMPARE(issues.at(0).entry, 1);
        QVERIFY(issues.at(0).message.contains(u"فائل"_s));
    }
};

QTEST_GUILESS_MAIN(GlossaryTest)

#include "glossarytest.moc"
