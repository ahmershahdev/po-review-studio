#include "entrymodel.h"
#include "mainwindow.h"

#include <KActionCollection>
#include <KConfigGroup>
#include <KLocalizedString>
#include <KSharedConfig>
#include <KToolBar>

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QFile>
#include <QFileDialog>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTabBar>
#include <QTabWidget>
#include <QTableView>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>
#include <QTreeWidget>

#include <functional>
#include <memory>

using namespace Qt::Literals::StringLiterals;

class UserJourneyTest : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_dir;
    QString m_path;
    QString m_dialogText;
    int m_pendingDialogs = 0;

    struct Ui {
        QTableView *table;
        QPlainTextEdit *editor;
        QTreeWidget *issues;
        QTreeWidget *glossary;
        QTreeWidget *memory;
        QTabWidget *sideTabs;
        QTabBar *forms;
    };

    Ui ui(MainWindow &window)
    {
        return {window.findChild<QTableView *>(u"entryTable"_s),
                window.findChild<QPlainTextEdit *>(u"translationEdit"_s),
                window.findChild<QTreeWidget *>(u"issueList"_s),
                window.findChild<QTreeWidget *>(u"glossaryList"_s),
                window.findChild<QTreeWidget *>(u"memoryList"_s),
                window.findChild<QTabWidget *>(u"sideTabs"_s),
                window.findChild<QTabBar *>(u"formTabs"_s)};
    }

    bool showWindow(MainWindow &window)
    {
        window.resize(1200, 900);
        window.show();
        window.activateWindow();
        return QTest::qWaitForWindowActive(&window);
    }

    QByteArray readFile(const QString &path)
    {
        QFile file(path);
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    }

    static QString dialogText(QWidget *dialog)
    {
        QStringList texts;
        for (const QLabel *label : dialog->findChildren<QLabel *>()) {
            texts.append(label->text());
        }
        return texts.join(u'\n');
    }

    void onNextDialog(bool fileDialog, const std::function<void(QWidget *)> &action)
    {
        ++m_pendingDialogs;
        auto *timer = new QTimer(this);
        timer->setInterval(10);
        auto clock = std::make_shared<QElapsedTimer>();
        clock->start();
        connect(timer, &QTimer::timeout, this, [this, timer, clock, fileDialog, action] {
            QWidget *dialog = QApplication::activeModalWidget();
            if (!dialog || !dialog->isVisible() || bool(qobject_cast<QFileDialog *>(dialog)) != fileDialog) {
                if (clock->elapsed() > 5000) {
                    timer->stop();
                    timer->deleteLater();
                    if (auto *other = qobject_cast<QDialog *>(dialog)) {
                        qWarning() << "Unexpected dialog" << other->metaObject()->className() << dialogText(other);
                        other->reject();
                    }
                }
                return;
            }
            timer->stop();
            timer->deleteLater();
            --m_pendingDialogs;
            m_dialogText = dialogText(dialog);
            action(dialog);
        });
        timer->start();
    }

    void answer(const QString &button)
    {
        onNextDialog(false, [button](QWidget *dialog) {
            for (QAbstractButton *candidate : dialog->findChildren<QAbstractButton *>()) {
                if (candidate->isVisible() && candidate->text().remove(u'&') == button) {
                    QTest::mouseClick(candidate, Qt::LeftButton);
                    return;
                }
            }
            qWarning() << "No button" << button;
            QTest::keyClick(dialog, Qt::Key_Escape);
        });
    }

    void choose(const QString &path)
    {
        onNextDialog(true, [path](QWidget *dialog) {
            auto *files = static_cast<QFileDialog *>(dialog);
            if (path.isEmpty()) {
                QTest::keyClick(dialog, Qt::Key_Escape);
                return;
            }
            files->findChild<QLineEdit *>(u"fileNameEdit"_s)->setText(path);
            static_cast<QDialog *>(files)->accept();
        });
    }

    void clickRow(QTableView *table, int row)
    {
        const QRect rect = table->visualRect(table->model()->index(row, EntryModel::SourceColumn));
        QTest::mouseClick(table->viewport(), Qt::LeftButton, {}, rect.center());
    }

    void clickTab(QTabWidget *tabs, int index)
    {
        QTabBar *bar = tabs->tabBar();
        QTest::mouseClick(bar, Qt::LeftButton, {}, bar->tabRect(index).center());
        QApplication::processEvents();
    }

    void doubleClick(QTreeWidget *list, int row)
    {
        const QRect rect = list->visualItemRect(list->topLevelItem(row));
        QTest::mouseClick(list->viewport(), Qt::LeftButton, {}, rect.center());
        QTest::mouseDClick(list->viewport(), Qt::LeftButton, {}, rect.center());
    }

    bool press(MainWindow &window, Qt::Key key)
    {
        window.activateWindow();
        if (!QTest::qWaitForWindowActive(&window)) {
            return false;
        }
        QTest::keyClick(window.windowHandle(), key, Qt::ControlModifier);
        return true;
    }

    void type(QWidget *widget, const QString &text)
    {
        for (const QChar c : text) {
            QTest::sendKeyEvent(QTest::Click, widget, Qt::Key_unknown, QString(c), Qt::NoModifier);
        }
    }

    void replaceText(QPlainTextEdit *editor, const QString &text)
    {
        editor->setFocus();
        QTest::keyClick(editor, Qt::Key_A, Qt::ControlModifier);
        type(editor, text);
    }

    void clickToolButton(MainWindow &window, const QString &action)
    {
        QWidget *button = window.toolBar()->widgetForAction(window.actionCollection()->action(action));
        QVERIFY(button);
        QTest::mouseClick(button, Qt::LeftButton);
    }

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
        KLocalizedString::setApplicationDomain("poreviewstudio");
        QVERIFY(m_dir.isValid());
    }

    void init()
    {
        KSharedConfig::openConfig()->deleteGroup(u"General"_s);
        KSharedConfig::openConfig()->sync();
        m_path = m_dir.filePath(u"sample.po"_s);
        QFile::setPermissions(m_path, QFile::ReadOwner | QFile::WriteOwner);
        QFile::remove(m_path);
        QVERIFY(QFile::copy(QFINDTESTDATA("data/sample_ur.po"), m_path));
        QFile::setPermissions(m_path, QFile::ReadOwner | QFile::WriteOwner);
        m_dialogText.clear();
    }

    void cleanup()
    {
        QFile::setPermissions(m_path, QFile::ReadOwner | QFile::WriteOwner);
        const int pending = m_pendingDialogs;
        m_pendingDialogs = 0;
        qDeleteAll(findChildren<QTimer *>());
        QCOMPARE(pending, 0);
    }

    void reviewAFile()
    {
        MainWindow window;
        QVERIFY(showWindow(window));
        const Ui w = ui(window);
        QVERIFY(!w.editor->isEnabled());

        choose(m_path);
        QVERIFY(press(window, Qt::Key_O));
        QCOMPARE(window.windowTitle().contains(u"sample.po"_s), true);
        QCOMPARE(w.table->model()->rowCount(), 8);
        QCOMPARE(window.statusBar()->findChild<QLabel *>()->text(), u"8 entries, 4 issues"_s);

        clickToolButton(window, u"show_issues_only"_s);
        QCOMPARE(w.table->model()->rowCount(), 4);
        clickRow(w.table, 0);
        QCOMPARE(w.editor->toPlainText(), u"%1 کاپی ہو گیا"_s);
        QCOMPARE(w.issues->topLevelItemCount(), 1);
        QCOMPARE(w.sideTabs->tabText(0), u"Issues (1)"_s);

        replaceText(w.editor, u"%1 کو %2 میں کاپی کیا گیا"_s);
        QVERIFY(window.isWindowModified());
        QTRY_COMPARE(w.issues->topLevelItemCount(), 0);
        QCOMPARE(w.sideTabs->tabText(0), u"Issues"_s);

        QVERIFY(press(window, Qt::Key_S));
        QVERIFY(!window.isWindowModified());
        QVERIFY(readFile(m_path).contains(u"msgstr \"%1 کو %2 میں کاپی کیا گیا\""_s.toUtf8()));

        clickToolButton(window, u"show_issues_only"_s);
        QCOMPARE(w.table->model()->rowCount(), 8);
        clickRow(w.table, 6);
        QVERIFY(window.actionCollection()->action(u"toggle_fuzzy"_s)->isChecked());
        QVERIFY(press(window, Qt::Key_U));
        QCOMPARE(w.table->model()->index(6, EntryModel::StateColumn).data().toString(), u"Translated"_s);
        QVERIFY(window.isWindowModified());

        answer(u"Cancel"_s);
        QVERIFY(!window.close());
        QVERIFY(m_dialogText.contains(u"unsaved changes"_s));
        QVERIFY(window.isVisible());

        answer(u"Discard"_s);
        QVERIFY(window.close());
        QVERIFY(readFile(m_path).contains("#, fuzzy"));
    }

    void saveWhenClosing()
    {
        MainWindow window;
        QVERIFY(showWindow(window));
        QVERIFY(window.openPath(m_path));
        const Ui w = ui(window);
        clickRow(w.table, 2);
        QCOMPARE(w.forms->count(), 2);
        QTest::mouseClick(w.forms, Qt::LeftButton, {}, w.forms->tabRect(1).center());
        QCOMPARE(w.editor->toPlainText(), u"%1 فائلیں"_s);
        replaceText(w.editor, u"%1 فائلیں ہیں"_s);

        answer(u"Save"_s);
        QVERIFY(window.close());
        QVERIFY(readFile(m_path).contains(u"msgstr[1] \"%1 فائلیں ہیں\""_s.toUtf8()));
    }

    void openWhileModified()
    {
        MainWindow window;
        QVERIFY(showWindow(window));
        QVERIFY(window.openPath(m_path));
        const Ui w = ui(window);
        clickRow(w.table, 0);
        replaceText(w.editor, u"x"_s);

        answer(u"Cancel"_s);
        QVERIFY(press(window, Qt::Key_O));
        QVERIFY(window.isWindowModified());

        answer(u"Discard"_s);
        choose(QString());
        QVERIFY(press(window, Qt::Key_O));
        QVERIFY(window.windowTitle().contains(u"sample.po"_s));

        const QString other = m_dir.filePath(u"other.po"_s);
        QFile::remove(other);
        QVERIFY(QFile::copy(QFINDTESTDATA("data/tm/ur_a.po"), other));
        answer(u"Discard"_s);
        choose(other);
        QVERIFY(press(window, Qt::Key_O));
        QVERIFY(window.windowTitle().contains(u"other.po"_s));
        QVERIFY(!window.isWindowModified());
    }

    void errorsAreShown()
    {
        MainWindow window;
        QVERIFY(showWindow(window));

        const QString broken = m_dir.filePath(u"broken.po"_s);
        QFile file(broken);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("msgid \"a\"\nmsgfoo \"b\"\n");
        file.close();
        answer(u"OK"_s);
        QVERIFY(!window.openPath(broken));
        QVERIFY(m_dialogText.contains(u"Line 2: Unknown keyword msgfoo."_s));

        answer(u"OK"_s);
        QVERIFY(!window.loadGlossary(m_dir.filePath(u"missing.tbx"_s)));
        QVERIFY(m_dialogText.contains(u"missing.tbx"_s));

        QVERIFY(window.openPath(m_path));
        const Ui w = ui(window);
        clickRow(w.table, 0);
        QFile::setPermissions(m_path, QFile::ReadOwner);
        if (QFileInfo(m_path).isWritable()) {
            QSKIP("Read-only files are still writable for this user (root?), so a failed save cannot be tested.");
        }
        replaceText(w.editor, u"x"_s);
        answer(u"OK"_s);
        QVERIFY(press(window, Qt::Key_S));
        QVERIFY(m_dialogText.contains(u"Could not save"_s));
        QVERIFY(window.isWindowModified());
    }

    void glossaryAndMemoryFromTheMenus()
    {
        const QString glossaryPath = QFINDTESTDATA("data/glossary.tbx");
        const QString memoryPath = QFINDTESTDATA("data/tm");
        {
            MainWindow window;
            QVERIFY(showWindow(window));
            QVERIFY(window.openPath(m_path));
            QAction *loadGlossary = window.actionCollection()->action(u"load_glossary"_s);
            QAction *setMemory = window.actionCollection()->action(u"set_tm_folder"_s);

            choose(QString());
            loadGlossary->trigger();
            choose(QString());
            setMemory->trigger();
            QVERIFY(!KSharedConfig::openConfig()->group(u"General"_s).hasKey("GlossaryPath"));
            QVERIFY(!KSharedConfig::openConfig()->group(u"General"_s).hasKey("TranslationMemoryFolder"));

            choose(glossaryPath);
            loadGlossary->trigger();
            choose(memoryPath);
            setMemory->trigger();
            QCOMPARE(QFileInfo(KSharedConfig::openConfig()->group(u"General"_s).readEntry("GlossaryPath")), QFileInfo(glossaryPath));
            QCOMPARE(QFileInfo(KSharedConfig::openConfig()->group(u"General"_s).readEntry("TranslationMemoryFolder")), QFileInfo(memoryPath));
        }

        MainWindow window;
        QVERIFY(showWindow(window));
        QVERIFY(window.openPath(m_path));
        const Ui w = ui(window);

        clickRow(w.table, 1);
        clickTab(w.sideTabs, 2);
        QCOMPARE(w.sideTabs->tabText(2), u"Translation Memory (1)"_s);
        const QString before = w.editor->toPlainText();
        doubleClick(w.memory, 0);
        QCOMPARE(w.editor->toPlainText(), u"%1 کو %2 میں کاپی کیا گیا"_s);
        QTest::keyClick(w.editor, Qt::Key_Z, Qt::ControlModifier);
        QCOMPARE(w.editor->toPlainText(), before);

        clickRow(w.table, 3);
        clickTab(w.sideTabs, 1);
        QCOMPARE(w.sideTabs->tabText(1), u"Glossary (1)"_s);
        replaceText(w.editor, u"x "_s);
        doubleClick(w.glossary, 0);
        QCOMPARE(w.editor->toPlainText(), u"x ترتیبات"_s);
    }

    void filterCanEmptyTheTable()
    {
        const QString clean = m_dir.filePath(u"clean.po"_s);
        QFile file(clean);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("msgid \"\"\nmsgstr \"Language: ur\\n\"\n\nmsgid \"a\"\nmsgstr \"b\"\n");
        file.close();

        MainWindow window;
        QVERIFY(showWindow(window));
        QVERIFY(window.openPath(clean));
        const Ui w = ui(window);
        QVERIFY(w.editor->isEnabled());
        QCOMPARE(w.editor->toPlainText(), u"b"_s);

        clickToolButton(window, u"show_issues_only"_s);
        QCOMPARE(w.table->model()->rowCount(), 0);
        QVERIFY(!w.editor->isEnabled());
        QVERIFY(w.editor->toPlainText().isEmpty());
        QVERIFY(!window.actionCollection()->action(u"toggle_fuzzy"_s)->isEnabled());
    }
};

QTEST_MAIN(UserJourneyTest)

#include "userjourneytest.moc"
