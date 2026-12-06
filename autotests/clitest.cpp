#include "clirunner.h"
#include "pofile.h"

#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::Literals::StringLiterals;

class CliTest : public QObject
{
    Q_OBJECT

private:
    QString m_out;
    QString m_err;

    int run(const QStringList &arguments)
    {
        m_out.clear();
        m_err.clear();
        QTextStream out(&m_out);
        QTextStream err(&m_err);
        const int code = runCli(QStringList{u"po-review-check"_s} + arguments, out, err);
        out.flush();
        err.flush();
        return code;
    }

    QString sample() const
    {
        return QFINDTESTDATA("data/sample_ur.po");
    }

private Q_SLOTS:
    void textOutput()
    {
        QCOMPARE(run({sample()}), 1);
        const QStringList lines = m_out.split(u'\n', Qt::SkipEmptyParts);
        QCOMPARE(lines.size(), 5);
        QCOMPARE(lines.at(0), sample() + u":21: error: Missing in the translation: %2 [placeholders]"_s);
        QVERIFY(lines.at(1).contains(u": warning: "_s));
        QVERIFY(lines.at(1).endsWith(u"[bidi-marks]"_s));
        QCOMPARE(lines.at(4), u"1 error, 3 warnings in 1 file"_s);
        QVERIFY(m_err.isEmpty());
    }

    void failOn()
    {
        QCOMPARE(run({u"--checks"_s, u"bidi-marks,edge-whitespace"_s, sample()}), 0);
        QCOMPARE(run({u"--checks"_s, u"bidi-marks"_s, u"--fail-on"_s, u"warning"_s, sample()}), 1);
        QCOMPARE(run({u"--fail-on"_s, u"never"_s, sample()}), 0);
        QCOMPARE(run({u"--checks"_s, u"plural-forms"_s, u"--fail-on"_s, u"warning"_s, sample()}), 0);
    }

    void jsonOutput()
    {
        QCOMPARE(run({u"--format"_s, u"json"_s, sample()}), 1);
        const QJsonArray array = QJsonDocument::fromJson(m_out.toUtf8()).array();
        QCOMPARE(array.size(), 4);
        const QJsonObject first = array.at(0).toObject();
        QCOMPARE(first.value(u"line"_s).toInt(), 21);
        QCOMPARE(first.value(u"check"_s).toString(), u"placeholders"_s);
        QCOMPARE(first.value(u"severity"_s).toString(), u"error"_s);
        QCOMPARE(first.value(u"msgid"_s).toString(), u"Copied %1 to %2"_s);
    }

    void githubOutput()
    {
        QCOMPARE(run({u"--format"_s, u"github"_s, u"--checks"_s, u"placeholders"_s, sample()}), 1);
        QVERIFY(m_out.startsWith(u"::error file="_s));
        QVERIFY(m_out.contains(u",line=21,title=placeholders::Missing in the translation: %252\n"_s));
    }

    void gitlabOutput()
    {
        QCOMPARE(run({u"--format"_s, u"gitlab"_s, sample()}), 1);
        const QJsonArray array = QJsonDocument::fromJson(m_out.toUtf8()).array();
        QCOMPARE(array.size(), 4);
        const QJsonObject first = array.at(0).toObject();
        QCOMPARE(first.value(u"severity"_s).toString(), u"major"_s);
        QCOMPARE(first.value(u"location"_s).toObject().value(u"lines"_s).toObject().value(u"begin"_s).toInt(), 21);
        QCOMPARE(first.value(u"fingerprint"_s).toString().size(), 32);
        QVERIFY(first.value(u"fingerprint"_s) != array.at(1).toObject().value(u"fingerprint"_s));
    }

    void folders()
    {
        QCOMPARE(run({QFINDTESTDATA("data/tm")}), 0);
        QCOMPARE(m_out.trimmed(), u"0 errors, 0 warnings in 3 files"_s);
    }

    void glossary()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(u"x.po"_s);
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(u"msgid \"\"\nmsgstr \"Language: ur\\n\"\n\nmsgid \"Open file\"\nmsgstr \"دستاویز کھولیں\"\n"_s.toUtf8());
        file.close();

        QCOMPARE(run({path}), 0);
        QCOMPARE(run({u"--glossary"_s, QFINDTESTDATA("data/glossary.tbx"), u"--fail-on"_s, u"warning"_s, path}), 1);
        QVERIFY(m_out.contains(u"[glossary]"_s));
        QCOMPARE(run({u"--checks"_s, u"glossary"_s, path}), 2);
        QVERIFY(m_err.contains(u"--glossary"_s));
    }

    void fix()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(u"sample.po"_s);
        QVERIFY(QFile::copy(sample(), path));
        QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner);

        QCOMPARE(run({u"--fix"_s, u"script-mix,bidi-marks"_s, u"--fail-on"_s, u"never"_s, path}), 0);
        QVERIFY(m_err.contains(u"fixed 2 translations"_s));
        QVERIFY(!m_out.contains(u"[script-mix]"_s));
        QVERIFY(!m_out.contains(u"[bidi-marks]"_s));

        PoFile saved;
        QVERIFY(saved.load(path));
        QCOMPARE(saved.entries().at(5).msgstr.at(0), u"کتاب"_s);
    }

    void longSourceIsShortened()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(u"long.po"_s);
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("msgid \"%1 " + QByteArray(70, 'a') + "\"\nmsgstr \"b\"\n");
        file.close();

        QCOMPARE(run({u"--format"_s, u"json"_s, path}), 1);
        const QString msgid = QJsonDocument::fromJson(m_out.toUtf8()).array().at(0).toObject().value(u"msgid"_s).toString();
        QCOMPARE(msgid.size(), 60);
        QVERIFY(msgid.endsWith(u"..."_s));
    }

    void fixThatCannotBeSaved()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(u"sample.po"_s);
        QVERIFY(QFile::copy(sample(), path));
        QFile::setPermissions(path, QFile::ReadOwner);
        if (QFileInfo(path).isWritable()) {
            QSKIP("Read-only files are still writable for this user (root?), so a failed save cannot be tested.");
        }
        const int code = run({u"--fix"_s, u"script-mix"_s, path});
        QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner);
        QCOMPARE(code, 2);
        QVERIFY(m_err.startsWith(path + u": "_s));
        QVERIFY(!m_err.contains(u"fixed"_s));
        QVERIFY(m_out.endsWith(u"in 1 file\n"_s));
    }

    void listChecks()
    {
        QCOMPARE(run({u"--list-checks"_s}), 0);
        QVERIFY(m_out.contains(u"placeholders\t"_s));
        QVERIFY(m_out.contains(u"glossary\t"_s));
    }

    void usageErrors_data()
    {
        QTest::addColumn<QStringList>("arguments");

        QTest::newRow("no files") << QStringList();
        QTest::newRow("unknown option") << QStringList{u"--nope"_s, sample()};
        QTest::newRow("unknown format") << QStringList{u"--format"_s, u"xml"_s, sample()};
        QTest::newRow("unknown severity") << QStringList{u"--fail-on"_s, u"info"_s, sample()};
        QTest::newRow("unknown check") << QStringList{u"--checks"_s, u"spelling"_s, sample()};
        QTest::newRow("fix without fix") << QStringList{u"--fix"_s, u"placeholders"_s, sample()};
        QTest::newRow("missing file") << QStringList{u"missing.po"_s};
        QTest::newRow("bad glossary") << QStringList{u"--glossary"_s, u"missing.tbx"_s, sample()};
    }

    void usageErrors()
    {
        QFETCH(QStringList, arguments);
        QCOMPARE(run(arguments), 2);
        QVERIFY(!m_err.isEmpty());
    }

    void unreadableFileStillReportsOthers()
    {
        QTemporaryDir dir;
        const QString broken = dir.filePath(u"broken.po"_s);
        QFile file(broken);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("msgid \"a\"\nmsgfoo \"b\"\n");
        file.close();

        QCOMPARE(run({broken, sample()}), 2);
        QVERIFY(m_err.contains(u"Line 2:"_s));
        QVERIFY(m_out.contains(u"[placeholders]"_s));
    }

    void help()
    {
        QCOMPARE(run({u"--help"_s}), 0);
        QVERIFY(m_out.contains(u"--fail-on"_s));
    }
};

QTEST_GUILESS_MAIN(CliTest)

#include "clitest.moc"
