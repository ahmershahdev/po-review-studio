#pragma once

#include "checks.h"

#include <QAbstractTableModel>
#include <QHash>
#include <QList>

class EntryModel : public QAbstractTableModel
{
    Q_OBJECT

public:
    enum Column { NumberColumn, ContextColumn, SourceColumn, TranslationColumn, StateColumn, IssuesColumn, ColumnCount };
    enum Role { IssueCountRole = Qt::UserRole + 1 };

    using QAbstractTableModel::QAbstractTableModel;

    void setFile(const PoFile *file, const QList<Issue> &issues);
    void setIssues(const QList<Issue> &issues);
    void entryChanged(int entry);
    int entryIndex(int row) const;
    QList<Issue> issuesForEntry(int entry) const;

    int rowCount(const QModelIndex &parent = {}) const override;
    int columnCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

private:
    const PoFile *m_file = nullptr;
    QList<int> m_rows;
    QList<Issue> m_issues;
    QHash<int, int> m_issueCounts;
};
