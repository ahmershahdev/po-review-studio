#include "pofile.h"
#include "translationmemory.h"

#include <QTest>

using namespace Qt::Literals::StringLiterals;

class TranslationMemoryTest : public QObject
{
    Q_OBJECT

private:
    TranslationMemory m_memory;

private Q_SLOTS:
    void initTestCase()
    {
        QCOMPARE(m_memory.loadDirectory(QFINDTESTDATA("data/tm"), u"ur_PK"_s), 2);
        QCOMPARE(m_memory.size(), 5);
    }

    void exactThenFuzzy()
    {
        const QList<TmMatch> matches = m_memory.lookup(u"Open file"_s);
        QCOMPARE(matches.size(), 2);
        QCOMPARE(matches.at(0).score, 100);
        QCOMPARE(matches.at(0).translation, u"فائل کھولیں"_s);
        QVERIFY(matches.at(0).origin.endsWith(u"more/ur_b.po"_s));
        QCOMPARE(matches.at(1).score, 66);
        QCOMPARE(matches.at(1).translation, u"یہ فائل کھولیں"_s);
    }

    void sameWordsIsNotExact()
    {
        const QList<TmMatch> matches = m_memory.lookup(u"Open &File!"_s);
        QVERIFY(!matches.isEmpty());
        QCOMPARE(matches.at(0).score, 99);
        QCOMPARE(matches.at(0).source, u"Open file"_s);
    }

    void minimumScoreAndLimit()
    {
        QCOMPARE(m_memory.lookup(u"Open file"_s, 5, 40).size(), 4);
        QCOMPARE(m_memory.lookup(u"Open file"_s, 1, 40).size(), 1);
    }

    void skipsFuzzyUntranslatedAndOtherLanguages()
    {
        QVERIFY(m_memory.lookup(u"Delete file"_s, 5, 100).isEmpty());
        QVERIFY(m_memory.lookup(u"Untranslated"_s).isEmpty());
        for (const TmMatch &match : m_memory.lookup(u"Open file"_s, 10, 0)) {
            QVERIFY(match.translation != u"Datei öffnen");
        }
    }

    void placeholdersOnly()
    {
        PoFile file;
        QVERIFY(file.parse(u"msgid \"%1\"\nmsgstr \"%1\"\n"_s.toUtf8()));
        TranslationMemory memory;
        QCOMPARE(memory.addFile(file, u"x.po"_s), 1);
        QCOMPARE(memory.lookup(u"%1"_s).size(), 1);
        QCOMPARE(memory.lookup(u"%2"_s).size(), 0);
    }

    void sameTranslationListedOnce()
    {
        PoFile file;
        QVERIFY(file.parse(u"msgid \"Open file\"\nmsgstr \"فائل کھولیں\"\n\nmsgid \"Open the file\"\nmsgstr \"فائل کھولیں\"\n"_s.toUtf8()));
        TranslationMemory memory;
        memory.addFile(file, u"a.po"_s);
        const QList<TmMatch> matches = memory.lookup(u"Open file"_s);
        QCOMPARE(matches.size(), 1);
        QCOMPARE(matches.at(0).score, 100);
    }

    void unknownText()
    {
        QVERIFY(m_memory.lookup(u"Completely different words"_s).isEmpty());
    }
};

QTEST_GUILESS_MAIN(TranslationMemoryTest)

#include "translationmemorytest.moc"
