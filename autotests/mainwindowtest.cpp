#include "entrymodel.h"
#include "mainwindow.h"

#include <KActionCollection>
#include <KLocalizedString>

#include <QAction>
#include <QFile>
#include <QPlainTextEdit>
#include <QStandardPaths>
#include <QTabBar>
#include <QTabWidget>
#include <QTableView>
#include <QTemporaryDir>
#include <QTest>
#include <QTreeWidget>

using namespace Qt::Literals::StringLiterals;

class MainWindowTest : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_dir;
    QString m_path;

    QByteArray readFile(const QString &path)
    {
        QFile file(path);
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    }

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        KLocalizedString::setApplicationDomain("poreviewstudio");
        QVERIFY(m_dir.isValid());
    }

    void init()
    {
        m_path = m_dir.filePath(u"sample.po"_s);
        QFile::remove(m_path);
        QVERIFY(QFile::copy(QFINDTESTDATA("data/sample_ur.po"), m_path));
        QFile::setPermissions(m_path, QFile::ReadOwner | QFile::WriteOwner);
    }

    void editAndSave()
    {
        MainWindow window;
        QVERIFY(window.openPath(m_path));
        auto *table = window.findChild<QTableView *>(u"entryTable"_s);
        auto *editor = window.findChild<QPlainTextEdit *>(u"translationEdit"_s);
        auto *issues = window.findChild<QTreeWidget *>(u"issueList"_s);
        QAction *save = window.actionCollection()->action(u"file_save"_s);
        QVERIFY(table && editor && issues && save);
        QVERIFY(!save->isEnabled());

        table->selectRow(1);
        QCOMPARE(editor->toPlainText(), u"%1 کاپی ہو گیا"_s);
        QCOMPARE(issues->topLevelItemCount(), 1);

        const QString fixed = u"%1 کو %2 میں کاپی کیا گیا"_s;
        editor->setPlainText(fixed);
        QVERIFY(save->isEnabled());
        QVERIFY(window.isWindowModified());
        QCOMPARE(table->model()->index(1, EntryModel::TranslationColumn).data().toString(), fixed);
        QTRY_COMPARE(issues->topLevelItemCount(), 0);

        save->trigger();
        QVERIFY(!save->isEnabled());
        QVERIFY(!window.isWindowModified());

        PoFile expected;
        QVERIFY(expected.load(QFINDTESTDATA("data/sample_ur.po")));
        QVERIFY(expected.setTranslation(2, 0, fixed));
        QCOMPARE(readFile(m_path), expected.serialize());
    }

    void pluralTabs()
    {
        MainWindow window;
        QVERIFY(window.openPath(m_path));
        auto *table = window.findChild<QTableView *>(u"entryTable"_s);
        auto *tabs = window.findChild<QTabBar *>(u"formTabs"_s);
        auto *editor = window.findChild<QPlainTextEdit *>(u"translationEdit"_s);

        table->selectRow(2);
        QCOMPARE(tabs->count(), 2);
        QCOMPARE(editor->toPlainText(), u"ایک فائل"_s);
        tabs->setCurrentIndex(1);
        QCOMPARE(editor->toPlainText(), u"%1 فائلیں"_s);

        editor->setPlainText(u"%1 فائلیں ہیں"_s);
        table->selectRow(0);
        QCOMPARE(tabs->count(), 0);
        table->selectRow(2);
        tabs->setCurrentIndex(1);
        QCOMPARE(editor->toPlainText(), u"%1 فائلیں ہیں"_s);
    }

    void toggleFuzzy()
    {
        MainWindow window;
        QVERIFY(window.openPath(m_path));
        auto *table = window.findChild<QTableView *>(u"entryTable"_s);
        QAction *fuzzy = window.actionCollection()->action(u"toggle_fuzzy"_s);

        table->selectRow(6);
        QVERIFY(fuzzy->isChecked());
        fuzzy->trigger();
        QCOMPARE(table->model()->index(6, EntryModel::StateColumn).data().toString(), u"Translated"_s);
        window.actionCollection()->action(u"file_save"_s)->trigger();
        QVERIFY(!readFile(m_path).contains("#, fuzzy"));
    }

    void glossaryAndMemory()
    {
        MainWindow window;
        QVERIFY(window.openPath(m_path));
        QVERIFY(window.loadGlossary(QFINDTESTDATA("data/glossary.tbx")));
        window.setTranslationMemoryFolder(QFINDTESTDATA("data/tm"));
        auto *table = window.findChild<QTableView *>(u"entryTable"_s);
        auto *editor = window.findChild<QPlainTextEdit *>(u"translationEdit"_s);
        auto *glossary = window.findChild<QTreeWidget *>(u"glossaryList"_s);
        auto *memory = window.findChild<QTreeWidget *>(u"memoryList"_s);
        auto *tabs = window.findChild<QTabWidget *>(u"sideTabs"_s);
        QVERIFY(glossary && memory && tabs);

        table->selectRow(1);
        QCOMPARE(memory->topLevelItemCount(), 1);
        QTreeWidgetItem *match = memory->topLevelItem(0);
        QCOMPARE(match->text(0), u"100%"_s);
        QCOMPARE(match->text(3), u"ur_a.po"_s);
        QCOMPARE(tabs->tabText(2), u"Translation Memory (1)"_s);
        Q_EMIT memory->itemDoubleClicked(match, 0);
        QCOMPARE(editor->toPlainText(), u"%1 کو %2 میں کاپی کیا گیا"_s);
        QVERIFY(window.isWindowModified());

        table->selectRow(2);
        QCOMPARE(glossary->topLevelItemCount(), 1);
        QCOMPARE(glossary->topLevelItem(0)->text(0), u"file"_s);
        QCOMPARE(glossary->topLevelItem(0)->text(1), u"فائل"_s);
        QCOMPARE(tabs->tabText(1), u"Glossary (1)"_s);

        table->selectRow(3);
        QCOMPARE(glossary->topLevelItemCount(), 2);
        editor->setPlainText(QString());
        editor->insertPlainText(u"x"_s);
        Q_EMIT glossary->itemDoubleClicked(glossary->topLevelItem(0), 0);
        QCOMPARE(editor->toPlainText(), u"xترتیبات"_s);
    }

    void glossaryCheckInTable()
    {
        MainWindow window;
        QVERIFY(window.openPath(m_path));
        auto *table = window.findChild<QTableView *>(u"entryTable"_s);
        auto *editor = window.findChild<QPlainTextEdit *>(u"translationEdit"_s);
        auto *issues = window.findChild<QTreeWidget *>(u"issueList"_s);
        QVERIFY(window.loadGlossary(QFINDTESTDATA("data/glossary.tbx")));

        auto *forms = window.findChild<QTabBar *>(u"formTabs"_s);
        table->selectRow(2);
        QCOMPARE(issues->topLevelItemCount(), 0);
        editor->setPlainText(u"ایک دستاویز"_s);
        forms->setCurrentIndex(1);
        editor->setPlainText(u"%1 دستاویزات"_s);
        QTRY_COMPARE(issues->topLevelItemCount(), 1);
        QCOMPARE(issues->topLevelItem(0)->text(0), u"Glossary"_s);
    }

    void batchFix()
    {
        MainWindow window;
        QVERIFY(window.openPath(m_path));
        auto *table = window.findChild<QTableView *>(u"entryTable"_s);
        auto *editor = window.findChild<QPlainTextEdit *>(u"translationEdit"_s);

        table->selectRow(4);
        window.actionCollection()->action(u"fix_script-mix"_s)->trigger();
        QCOMPARE(editor->toPlainText(), u"کتاب"_s);
        QCOMPARE(table->model()->index(4, EntryModel::IssuesColumn).data(), QVariant());

        window.actionCollection()->action(u"fix_bidi-marks"_s)->trigger();
        QCOMPARE(table->model()->index(3, EntryModel::TranslationColumn).data().toString(), u"ترتیبات"_s);
    }
};

QTEST_MAIN(MainWindowTest)

#include "mainwindowtest.moc"
