#include "entrymodel.h"

#include <QAbstractItemModelTester>
#include <QBrush>
#include <QSignalSpy>
#include <QTest>

using namespace Qt::Literals::StringLiterals;

class EntryModelTest : public QObject
{
    Q_OBJECT

private:
    PoFile m_file;

    QVariant cell(const EntryModel &model, int row, int column, int role = Qt::DisplayRole)
    {
        return model.data(model.index(row, column), role);
    }

private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY(m_file.parse("msgid \"\"\nmsgstr \"Language: ur\\n\"\n\n"
                             "msgctxt \"menu\"\nmsgid \"a\\nb\"\nmsgstr \"\"\n\n"
                             "#, fuzzy\nmsgid \"c\"\nmsgstr \"d\\ne\"\n\n"
                             "msgid \"f\"\nmsgstr \"g\"\n\n"
                             "#~ msgid \"old\"\n#~ msgstr \"x\"\n"));
    }

    void rowsAndCells()
    {
        EntryModel model;
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        const QList<Issue> issues{{2, 0, u"placeholders"_s, Severity::Error, u"one"_s}, {2, -1, u"plural-forms"_s, Severity::Warning, u"two"_s}};
        model.setFile(&m_file, issues);

        QCOMPARE(model.rowCount(), 3);
        QCOMPARE(model.columnCount(), int(EntryModel::ColumnCount));
        QCOMPARE(model.rowCount(model.index(0, 0)), 0);
        QCOMPARE(model.columnCount(model.index(0, 0)), 0);
        QCOMPARE(model.entryIndex(0), 1);
        QCOMPARE(model.entryIndex(3), -1);

        QCOMPARE(cell(model, 0, EntryModel::NumberColumn), QVariant(1));
        QCOMPARE(cell(model, 0, EntryModel::ContextColumn).toString(), u"menu"_s);
        QCOMPARE(cell(model, 0, EntryModel::SourceColumn).toString(), u"a↵b"_s);
        QCOMPARE(cell(model, 0, EntryModel::SourceColumn, Qt::ToolTipRole).toString(), u"a\nb"_s);
        QCOMPARE(cell(model, 0, EntryModel::StateColumn).toString(), u"Untranslated"_s);
        QCOMPARE(cell(model, 0, EntryModel::IssuesColumn), QVariant());
        QCOMPARE(cell(model, 0, EntryModel::IssuesColumn, Qt::ForegroundRole), QVariant());

        QCOMPARE(cell(model, 1, EntryModel::TranslationColumn).toString(), u"d↵e"_s);
        QCOMPARE(cell(model, 1, EntryModel::TranslationColumn, Qt::ToolTipRole).toString(), u"d\ne"_s);
        QCOMPARE(cell(model, 1, EntryModel::StateColumn).toString(), u"Fuzzy"_s);
        QCOMPARE(cell(model, 1, EntryModel::IssuesColumn), QVariant(2));
        QCOMPARE(cell(model, 1, EntryModel::IssuesColumn, EntryModel::IssueCountRole), QVariant(2));
        QCOMPARE(cell(model, 1, EntryModel::IssuesColumn, Qt::ForegroundRole).value<QBrush>().color(), QColor(Qt::red));
        QCOMPARE(cell(model, 1, EntryModel::NumberColumn, Qt::TextAlignmentRole), QVariant(int(Qt::AlignRight | Qt::AlignVCenter)));
        QCOMPARE(cell(model, 1, EntryModel::SourceColumn, Qt::TextAlignmentRole), QVariant());
        QCOMPARE(cell(model, 1, EntryModel::SourceColumn, Qt::DecorationRole), QVariant());

        QCOMPARE(cell(model, 2, EntryModel::StateColumn).toString(), u"Translated"_s);
        QCOMPARE(model.issuesForEntry(2).size(), 2);
        QVERIFY(model.issuesForEntry(1).isEmpty());
        QCOMPARE(model.data(QModelIndex()), QVariant());
    }

    void headers()
    {
        EntryModel model;
        const QStringList expected{u"#"_s, u"Context"_s, u"Source"_s, u"Translation"_s, u"State"_s, u"Issues"_s};
        for (int column = 0; column < EntryModel::ColumnCount; ++column) {
            QCOMPARE(model.headerData(column, Qt::Horizontal).toString(), expected.at(column));
        }
        QCOMPARE(model.headerData(0, Qt::Vertical).toInt(), 1);
        QCOMPARE(model.headerData(0, Qt::Horizontal, Qt::ToolTipRole), QVariant());
    }

    void updates()
    {
        EntryModel model;
        QSignalSpy changed(&model, &QAbstractItemModel::dataChanged);
        model.setIssues({});
        QCOMPARE(changed.count(), 0);

        model.setFile(&m_file, {});
        model.setIssues({{3, 0, u"placeholders"_s, Severity::Error, u"one"_s}});
        QCOMPARE(changed.count(), 1);
        QCOMPARE(cell(model, 2, EntryModel::IssuesColumn), QVariant(1));

        model.entryChanged(2);
        QCOMPARE(changed.count(), 2);
        QCOMPARE(changed.last().at(0).toModelIndex().row(), 1);
        model.entryChanged(0);
        QCOMPARE(changed.count(), 2);

        model.setFile(nullptr, {});
        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(model.data(model.index(0, 0)), QVariant());
    }
};

QTEST_GUILESS_MAIN(EntryModelTest)

#include "entrymodeltest.moc"
