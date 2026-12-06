#pragma once

#include "checks.h"
#include "glossary.h"
#include "translationmemory.h"

#include <KXmlGuiWindow>

class EntryModel;
class QAction;
class QLabel;
class QModelIndex;
class QPlainTextEdit;
class QSortFilterProxyModel;
class QTabBar;
class QTabWidget;
class QTableView;
class QTimer;
class QTreeWidget;
class QTreeWidgetItem;

class MainWindow : public KXmlGuiWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

    bool openPath(const QString &path);
    bool loadGlossary(const QString &path);
    void setTranslationMemoryFolder(const QString &path);

protected:
    bool queryClose() override;

private:
    void setupActions();
    void readSettings();
    void openFile();
    bool saveFile();
    bool confirmDiscard();
    void chooseGlossary();
    void chooseTranslationMemoryFolder();
    void loadTranslationMemory();
    void setIssuesOnly(bool enabled);
    void setFuzzy(bool fuzzy);
    void applyBatchFix(const QString &checkId);
    void showEntry(const QModelIndex &proxyIndex);
    void showForm(int form);
    void translationEdited();
    void rerunChecks();
    void refreshIssueList();
    void refreshSuggestions();
    void useGlossaryTerm(QTreeWidgetItem *item);
    void useMemoryMatch(QTreeWidgetItem *item);
    void updateCaption();

    PoFile m_file;
    Glossary m_glossary;
    TranslationMemory m_memory;
    QString m_memoryFolder;
    QString m_memoryLanguage;
    CheckList m_checks;
    QList<Issue> m_issues;
    int m_currentEntry = -1;
    int m_currentForm = 0;
    bool m_loading = false;
    EntryModel *m_model = nullptr;
    QSortFilterProxyModel *m_proxy = nullptr;
    QTableView *m_table = nullptr;
    QPlainTextEdit *m_source = nullptr;
    QTabBar *m_forms = nullptr;
    QPlainTextEdit *m_translation = nullptr;
    QTabWidget *m_sideTabs = nullptr;
    QTreeWidget *m_issueList = nullptr;
    QTreeWidget *m_glossaryList = nullptr;
    QTreeWidget *m_memoryList = nullptr;
    QLabel *m_summary = nullptr;
    QTimer *m_checkTimer = nullptr;
    QAction *m_saveAction = nullptr;
    QAction *m_fuzzyAction = nullptr;
};
