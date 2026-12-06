#include "mainwindow.h"
#include "entrymodel.h"

#include <KActionCollection>
#include <KConfigGroup>
#include <KLocalizedString>
#include <KMessageBox>
#include <KSharedConfig>
#include <KStandardAction>
#include <KStandardGuiItem>

#include <QAction>
#include <QApplication>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QHeaderView>
#include <QLabel>
#include <QLocale>
#include <QPlainTextEdit>
#include <QSortFilterProxyModel>
#include <QSplitter>
#include <QStatusBar>
#include <QTabBar>
#include <QTabWidget>
#include <QTableView>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextOption>
#include <QTimer>
#include <QTreeWidget>
#include <QVBoxLayout>

using namespace Qt::Literals::StringLiterals;

namespace
{
QTreeWidget *createList(const QString &objectName, const QStringList &headers)
{
    auto *list = new QTreeWidget;
    list->setObjectName(objectName);
    list->setRootIsDecorated(false);
    list->setHeaderLabels(headers);
    return list;
}

KConfigGroup settings()
{
    return KSharedConfig::openConfig()->group(u"General"_s);
}
}

MainWindow::MainWindow(QWidget *parent)
    : KXmlGuiWindow(parent)
    , m_checks(defaultChecks())
{
    m_model = new EntryModel(this);
    m_proxy = new QSortFilterProxyModel(this);
    m_proxy->setSourceModel(m_model);
    m_proxy->setDynamicSortFilter(false);
    m_proxy->setFilterRole(EntryModel::IssueCountRole);
    m_proxy->setFilterKeyColumn(EntryModel::IssuesColumn);

    m_table = new QTableView;
    m_table->setObjectName(u"entryTable"_s);
    m_table->setModel(m_proxy);
    m_table->setSortingEnabled(true);
    m_table->sortByColumn(EntryModel::NumberColumn, Qt::AscendingOrder);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setWordWrap(false);
    m_table->verticalHeader()->hide();
    m_table->horizontalHeader()->setSectionResizeMode(EntryModel::SourceColumn, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(EntryModel::TranslationColumn, QHeaderView::Stretch);

    m_source = new QPlainTextEdit;
    m_source->setReadOnly(true);
    m_source->setPlaceholderText(i18n("Source"));
    QTextOption sourceOption = m_source->document()->defaultTextOption();
    sourceOption.setTextDirection(Qt::LayoutDirectionAuto);
    sourceOption.setAlignment(Qt::AlignLeading);
    m_source->document()->setDefaultTextOption(sourceOption);

    m_forms = new QTabBar;
    m_forms->setObjectName(u"formTabs"_s);
    m_forms->setDocumentMode(true);
    m_forms->hide();
    m_translation = new QPlainTextEdit;
    m_translation->setObjectName(u"translationEdit"_s);
    m_translation->setPlaceholderText(i18n("Translation"));
    m_translation->setEnabled(false);

    auto *translationPane = new QWidget;
    auto *translationLayout = new QVBoxLayout(translationPane);
    translationLayout->setContentsMargins(0, 0, 0, 0);
    translationLayout->setSpacing(0);
    translationLayout->addWidget(m_forms);
    translationLayout->addWidget(m_translation);

    m_issueList = createList(u"issueList"_s, {i18nc("@title:column", "Check"), i18nc("@title:column plural form", "Form"), i18nc("@title:column", "Problem")});
    m_glossaryList = createList(u"glossaryList"_s, {i18nc("@title:column", "Term"), i18nc("@title:column", "Translation")});
    m_memoryList = createList(u"memoryList"_s,
                              {i18nc("@title:column match percentage", "Match"),
                               i18nc("@title:column", "Source"),
                               i18nc("@title:column", "Translation"),
                               i18nc("@title:column", "File")});

    m_sideTabs = new QTabWidget;
    m_sideTabs->setObjectName(u"sideTabs"_s);
    m_sideTabs->setDocumentMode(true);
    m_sideTabs->addTab(m_issueList, i18n("Issues"));
    m_sideTabs->addTab(m_glossaryList, i18n("Glossary"));
    m_sideTabs->addTab(m_memoryList, i18n("Translation Memory"));

    auto *texts = new QSplitter(Qt::Vertical);
    texts->addWidget(m_source);
    texts->addWidget(translationPane);

    auto *details = new QSplitter(Qt::Horizontal);
    details->addWidget(texts);
    details->addWidget(m_sideTabs);

    auto *main = new QSplitter(Qt::Vertical);
    main->addWidget(m_table);
    main->addWidget(details);
    main->setStretchFactor(0, 3);
    main->setStretchFactor(1, 2);
    setCentralWidget(main);

    m_summary = new QLabel;
    statusBar()->addPermanentWidget(m_summary);

    m_checkTimer = new QTimer(this);
    m_checkTimer->setSingleShot(true);
    m_checkTimer->setInterval(300);
    connect(m_checkTimer, &QTimer::timeout, this, &MainWindow::rerunChecks);

    connect(m_table->selectionModel(), &QItemSelectionModel::currentRowChanged, this, &MainWindow::showEntry);
    connect(m_forms, &QTabBar::currentChanged, this, &MainWindow::showForm);
    connect(m_translation, &QPlainTextEdit::textChanged, this, &MainWindow::translationEdited);
    connect(m_glossaryList, &QTreeWidget::itemDoubleClicked, this, &MainWindow::useGlossaryTerm);
    connect(m_memoryList, &QTreeWidget::itemDoubleClicked, this, &MainWindow::useMemoryMatch);

    setComponentName(u"poreviewstudio"_s, i18n("PO Review Studio"));
    setupActions();
    setupGUI(Default);
    readSettings();
    updateCaption();
}

void MainWindow::setupActions()
{
    KStandardAction::open(this, &MainWindow::openFile, actionCollection());
    m_saveAction = KStandardAction::save(this, &MainWindow::saveFile, actionCollection());
    KStandardAction::quit(this, &QWidget::close, actionCollection());

    auto *issuesOnly = new QAction(QIcon::fromTheme(u"view-filter"_s), i18n("Show Only Entries with Issues"), this);
    issuesOnly->setCheckable(true);
    actionCollection()->addAction(u"show_issues_only"_s, issuesOnly);
    connect(issuesOnly, &QAction::toggled, this, &MainWindow::setIssuesOnly);

    m_fuzzyAction = new QAction(QIcon::fromTheme(u"flag"_s), i18n("Mark as Fuzzy"), this);
    m_fuzzyAction->setCheckable(true);
    m_fuzzyAction->setEnabled(false);
    actionCollection()->addAction(u"toggle_fuzzy"_s, m_fuzzyAction);
    KActionCollection::setDefaultShortcut(m_fuzzyAction, QKeySequence(Qt::CTRL | Qt::Key_U));
    connect(m_fuzzyAction, &QAction::triggered, this, &MainWindow::setFuzzy);

    auto *glossary = new QAction(QIcon::fromTheme(u"view-list-text"_s), i18n("Load Glossary…"), this);
    actionCollection()->addAction(u"load_glossary"_s, glossary);
    connect(glossary, &QAction::triggered, this, &MainWindow::chooseGlossary);

    auto *memory = new QAction(QIcon::fromTheme(u"folder-open"_s), i18n("Set Translation Memory Folder…"), this);
    actionCollection()->addAction(u"set_tm_folder"_s, memory);
    connect(memory, &QAction::triggered, this, &MainWindow::chooseTranslationMemoryFolder);

    for (const auto &check : m_checks) {
        if (check->fixName().isEmpty()) {
            continue;
        }
        auto *fix = new QAction(check->fixName(), this);
        actionCollection()->addAction(u"fix_"_s + check->id(), fix);
        const QString id = check->id();
        connect(fix, &QAction::triggered, this, [this, id] {
            applyBatchFix(id);
        });
    }
}

void MainWindow::readSettings()
{
    const KConfigGroup group = settings();
    const QString glossary = group.readEntry("GlossaryPath", QString());
    if (!glossary.isEmpty() && QFileInfo::exists(glossary)) {
        loadGlossary(glossary);
    }
    m_memoryFolder = group.readEntry("TranslationMemoryFolder", QString());
}

bool MainWindow::queryClose()
{
    return confirmDiscard();
}

bool MainWindow::confirmDiscard()
{
    if (!m_file.isModified()) {
        return true;
    }
    const auto answer = KMessageBox::warningTwoActionsCancel(this,
                                                             i18n("The file has unsaved changes. Save them?"),
                                                             i18n("Unsaved Changes"),
                                                             KStandardGuiItem::save(),
                                                             KStandardGuiItem::discard());
    if (answer == KMessageBox::PrimaryAction) {
        return saveFile();
    }
    return answer == KMessageBox::SecondaryAction;
}

void MainWindow::openFile()
{
    if (!confirmDiscard()) {
        return;
    }
    const QString path = QFileDialog::getOpenFileName(this, i18n("Open Translation File"), {}, i18n("Gettext catalogs (*.po *.pot)"));
    if (!path.isEmpty()) {
        openPath(path);
    }
}

bool MainWindow::openPath(const QString &path)
{
    PoFile file;
    if (!file.load(path)) {
        KMessageBox::error(this, i18n("Could not open %1:\n%2", path, file.errorString()), i18n("Cannot Open File"));
        return false;
    }

    m_checkTimer->stop();
    m_currentEntry = -1;
    m_model->setFile(nullptr, {});
    m_file = file;
    m_issues = runChecks(m_file, m_checks);
    m_model->setFile(&m_file, m_issues);

    QTextOption option = m_translation->document()->defaultTextOption();
    const Qt::LayoutDirection direction = QLocale(m_file.language()).textDirection();
    option.setTextDirection(direction);
    option.setAlignment((direction == Qt::RightToLeft ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignAbsolute);
    m_translation->document()->setDefaultTextOption(option);

    if (languageCode(m_file.language()) != m_memoryLanguage) {
        loadTranslationMemory();
    }

    updateCaption();
    if (m_proxy->rowCount() > 0) {
        m_table->selectRow(0);
    }
    return true;
}

bool MainWindow::saveFile()
{
    m_checkTimer->stop();
    if (!m_file.save()) {
        KMessageBox::error(this, i18n("Could not save %1:\n%2", m_file.fileName(), m_file.errorString()), i18n("Cannot Save File"));
        return false;
    }
    updateCaption();
    statusBar()->showMessage(i18n("Saved."), 3000);
    return true;
}

void MainWindow::chooseGlossary()
{
    const QString path = QFileDialog::getOpenFileName(this, i18n("Load Glossary"), QFileInfo(m_glossary.fileName()).path(), i18n("TBX glossaries (*.tbx)"));
    if (!path.isEmpty() && loadGlossary(path)) {
        settings().writeEntry("GlossaryPath", path);
        settings().sync();
    }
}

bool MainWindow::loadGlossary(const QString &path)
{
    Glossary glossary;
    if (!glossary.load(path)) {
        KMessageBox::error(this, i18n("Could not load %1:\n%2", path, glossary.errorString()), i18n("Cannot Load Glossary"));
        return false;
    }
    m_glossary = glossary;
    m_checks = defaultChecks(&m_glossary);
    rerunChecks();
    refreshSuggestions();
    statusBar()->showMessage(i18np("Loaded 1 glossary term.", "Loaded %1 glossary terms.", m_glossary.size()), 5000);
    return true;
}

void MainWindow::chooseTranslationMemoryFolder()
{
    const QString path = QFileDialog::getExistingDirectory(this, i18n("Translation Memory Folder"), m_memoryFolder);
    if (!path.isEmpty()) {
        setTranslationMemoryFolder(path);
        settings().writeEntry("TranslationMemoryFolder", path);
        settings().sync();
    }
}

void MainWindow::setTranslationMemoryFolder(const QString &path)
{
    m_memoryFolder = path;
    loadTranslationMemory();
    refreshSuggestions();
}

void MainWindow::loadTranslationMemory()
{
    m_memory.clear();
    m_memoryLanguage = languageCode(m_file.language());
    if (m_memoryFolder.isEmpty() || m_memoryLanguage.isEmpty()) {
        return;
    }
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const int files = m_memory.loadDirectory(m_memoryFolder, m_memoryLanguage);
    QApplication::restoreOverrideCursor();
    statusBar()->showMessage(i18np("Translation memory: 1 file", "Translation memory: %1 files", files) + u", "_s
                                 + i18np("1 translation", "%1 translations", m_memory.size()),
                             5000);
}

void MainWindow::setIssuesOnly(bool enabled)
{
    m_proxy->setFilterRegularExpression(enabled ? u"^[1-9]"_s : QString());
}

void MainWindow::setFuzzy(bool fuzzy)
{
    if (m_currentEntry >= 0 && m_file.setFuzzy(m_currentEntry, fuzzy)) {
        m_model->entryChanged(m_currentEntry);
        updateCaption();
    }
}

void MainWindow::applyBatchFix(const QString &checkId)
{
    int changed = 0;
    for (const auto &check : m_checks) {
        if (check->id() == checkId) {
            changed = applyFix(m_file, *check);
        }
    }
    if (changed > 0) {
        rerunChecks();
        showForm(m_currentForm);
        updateCaption();
    }
    statusBar()->showMessage(i18np("Changed 1 translation.", "Changed %1 translations.", changed), 5000);
}

void MainWindow::showEntry(const QModelIndex &proxyIndex)
{
    m_currentEntry = m_model->entryIndex(m_proxy->mapToSource(proxyIndex).row());
    m_translation->setEnabled(m_currentEntry >= 0);
    m_fuzzyAction->setEnabled(m_currentEntry >= 0);
    if (m_currentEntry < 0) {
        m_loading = true;
        m_source->clear();
        m_translation->clear();
        m_loading = false;
        m_forms->hide();
        refreshIssueList();
        refreshSuggestions();
        return;
    }
    const PoEntry &entry = m_file.entries().at(m_currentEntry);

    QString source = entry.msgid;
    if (entry.plural) {
        source += u"\n\n"_s + entry.msgidPlural;
    }
    m_source->setPlainText(source);
    m_fuzzyAction->setChecked(entry.isFuzzy());

    m_loading = true;
    while (m_forms->count() > 0) {
        m_forms->removeTab(0);
    }
    if (entry.plural) {
        for (int i = 0; i < entry.msgstr.size(); ++i) {
            m_forms->addTab(i18n("Form %1", i));
        }
    }
    m_forms->setVisible(entry.plural);
    m_loading = false;

    showForm(0);
    refreshIssueList();
    refreshSuggestions();
}

void MainWindow::showForm(int form)
{
    if (m_loading || m_currentEntry < 0) {
        return;
    }
    m_currentForm = qMax(0, form);
    m_loading = true;
    m_translation->setPlainText(m_file.entries().at(m_currentEntry).msgstr.value(m_currentForm));
    m_loading = false;
}

void MainWindow::translationEdited()
{
    if (m_loading || m_currentEntry < 0) {
        return;
    }
    if (m_file.setTranslation(m_currentEntry, m_currentForm, m_translation->toPlainText())) {
        m_model->entryChanged(m_currentEntry);
        m_checkTimer->start();
        updateCaption();
    }
}

void MainWindow::rerunChecks()
{
    m_issues = runChecks(m_file, m_checks);
    m_model->setIssues(m_issues);
    refreshIssueList();
    updateCaption();
}

void MainWindow::refreshIssueList()
{
    m_issueList->clear();
    const QList<Issue> issues = m_currentEntry >= 0 ? m_model->issuesForEntry(m_currentEntry) : QList<Issue>();
    for (const Issue &issue : issues) {
        QString checkName = issue.checkId;
        for (const auto &check : m_checks) {
            if (check->id() == issue.checkId) {
                checkName = check->name();
            }
        }
        auto *item = new QTreeWidgetItem(m_issueList, {checkName, issue.form >= 0 ? QString::number(issue.form) : QString(), issue.message});
        item->setIcon(0, QIcon::fromTheme(issue.severity == Severity::Error ? u"dialog-error"_s : u"dialog-warning"_s));
        item->setToolTip(2, issue.message);
    }
    m_issueList->resizeColumnToContents(0);
    m_sideTabs->setTabText(0, issues.isEmpty() ? i18n("Issues") : i18n("Issues (%1)", issues.size()));
}

void MainWindow::refreshSuggestions()
{
    m_glossaryList->clear();
    m_memoryList->clear();
    QList<GlossaryTerm> terms;
    QList<TmMatch> matches;
    if (m_currentEntry >= 0) {
        const PoEntry &entry = m_file.entries().at(m_currentEntry);
        QString source = entry.msgid;
        if (entry.plural) {
            source += u"\n"_s + entry.msgidPlural;
        }
        terms = m_glossary.termsIn(source, m_file.language());
        const QString current = QFileInfo(m_file.fileName()).absoluteFilePath();
        for (const TmMatch &match : m_memory.lookup(entry.msgid, 8)) {
            if (QFileInfo(match.origin).absoluteFilePath() != current) {
                matches.append(match);
            }
        }
    }
    for (const GlossaryTerm &term : std::as_const(terms)) {
        for (const QString &target : term.targets) {
            new QTreeWidgetItem(m_glossaryList, {term.source, target});
        }
    }
    for (const TmMatch &match : std::as_const(matches)) {
        auto *item = new QTreeWidgetItem(m_memoryList, {i18nc("match percentage", "%1%", match.score), match.source, match.translation, QFileInfo(match.origin).fileName()});
        item->setToolTip(3, QDir::toNativeSeparators(match.origin));
        item->setData(2, Qt::UserRole, match.translation);
    }
    m_glossaryList->resizeColumnToContents(0);
    m_memoryList->resizeColumnToContents(0);
    m_sideTabs->setTabText(1, terms.isEmpty() ? i18n("Glossary") : i18n("Glossary (%1)", terms.size()));
    m_sideTabs->setTabText(2, matches.isEmpty() ? i18n("Translation Memory") : i18n("Translation Memory (%1)", matches.size()));
}

void MainWindow::useGlossaryTerm(QTreeWidgetItem *item)
{
    m_translation->insertPlainText(item->text(1));
    m_translation->setFocus();
}

void MainWindow::useMemoryMatch(QTreeWidgetItem *item)
{
    QTextCursor cursor = m_translation->textCursor();
    cursor.select(QTextCursor::Document);
    cursor.insertText(item->data(2, Qt::UserRole).toString());
    m_translation->setFocus();
}

void MainWindow::updateCaption()
{
    const bool hasFile = !m_file.fileName().isEmpty();
    setCaption(hasFile ? QFileInfo(m_file.fileName()).fileName() : QString(), m_file.isModified());
    m_saveAction->setEnabled(m_file.isModified());
    if (hasFile) {
        m_summary->setText(i18np("1 entry", "%1 entries", m_model->rowCount()) + u", "_s + i18np("1 issue", "%1 issues", m_issues.size()));
    }
}
