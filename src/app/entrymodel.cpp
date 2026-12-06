#include "entrymodel.h"

#include <KLocalizedString>

#include <QBrush>

using namespace Qt::Literals::StringLiterals;

namespace
{
QString singleLine(const QString &text)
{
    QString result = text;
    result.replace(u'\n', u"↵"_s);
    return result;
}
}

void EntryModel::setFile(const PoFile *file, const QList<Issue> &issues)
{
    beginResetModel();
    m_file = file;
    m_issues = issues;
    m_rows.clear();
    m_issueCounts.clear();
    if (m_file) {
        const QList<PoEntry> &entries = m_file->entries();
        for (int i = 0; i < entries.size(); ++i) {
            if (!entries.at(i).isHeader() && !entries.at(i).obsolete) {
                m_rows.append(i);
            }
        }
    }
    for (const Issue &issue : issues) {
        ++m_issueCounts[issue.entry];
    }
    endResetModel();
}

void EntryModel::setIssues(const QList<Issue> &issues)
{
    m_issues = issues;
    m_issueCounts.clear();
    for (const Issue &issue : issues) {
        ++m_issueCounts[issue.entry];
    }
    if (!m_rows.isEmpty()) {
        Q_EMIT dataChanged(index(0, 0), index(int(m_rows.size()) - 1, ColumnCount - 1));
    }
}

void EntryModel::entryChanged(int entry)
{
    const int row = int(m_rows.indexOf(entry));
    if (row >= 0) {
        Q_EMIT dataChanged(index(row, 0), index(row, ColumnCount - 1));
    }
}

int EntryModel::entryIndex(int row) const
{
    return m_rows.value(row, -1);
}

QList<Issue> EntryModel::issuesForEntry(int entry) const
{
    QList<Issue> result;
    for (const Issue &issue : m_issues) {
        if (issue.entry == entry) {
            result.append(issue);
        }
    }
    return result;
}

int EntryModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

int EntryModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : ColumnCount;
}

QVariant EntryModel::data(const QModelIndex &index, int role) const
{
    if (!m_file || !index.isValid() || index.row() >= m_rows.size()) {
        return {};
    }
    const int entryNumber = m_rows.at(index.row());
    const PoEntry &entry = m_file->entries().at(entryNumber);
    const int issueCount = m_issueCounts.value(entryNumber);

    if (role == IssueCountRole) {
        return issueCount;
    }
    if (role == Qt::ForegroundRole && index.column() == IssuesColumn && issueCount > 0) {
        return QBrush(Qt::red);
    }
    if (role == Qt::TextAlignmentRole && (index.column() == NumberColumn || index.column() == IssuesColumn)) {
        return int(Qt::AlignRight | Qt::AlignVCenter);
    }
    if (role != Qt::DisplayRole && role != Qt::ToolTipRole) {
        return {};
    }

    switch (index.column()) {
    case NumberColumn:
        return index.row() + 1;
    case ContextColumn:
        return entry.msgctxt;
    case SourceColumn:
        return role == Qt::ToolTipRole ? entry.msgid : singleLine(entry.msgid);
    case TranslationColumn: {
        const QString text = entry.msgstr.value(0);
        return role == Qt::ToolTipRole ? text : singleLine(text);
    }
    case StateColumn:
        if (entry.isUntranslated()) {
            return i18n("Untranslated");
        }
        return entry.isFuzzy() ? i18n("Fuzzy") : i18n("Translated");
    default:
        return issueCount > 0 ? QVariant(issueCount) : QVariant();
    }
}

QVariant EntryModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole) {
        return QAbstractTableModel::headerData(section, orientation, role);
    }
    switch (section) {
    case NumberColumn:
        return i18nc("@title:column entry number", "#");
    case ContextColumn:
        return i18nc("@title:column", "Context");
    case SourceColumn:
        return i18nc("@title:column", "Source");
    case TranslationColumn:
        return i18nc("@title:column", "Translation");
    case StateColumn:
        return i18nc("@title:column", "State");
    default:
        return i18nc("@title:column", "Issues");
    }
}
