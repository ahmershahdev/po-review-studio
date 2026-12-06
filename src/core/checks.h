#pragma once

#include "glossary.h"
#include "pofile.h"

#include <QList>
#include <QString>

#include <memory>
#include <vector>

enum class Severity { Warning, Error };

struct Issue {
    int entry = -1;
    int form = -1;
    QString checkId;
    Severity severity = Severity::Warning;
    QString message;
};

class Check
{
public:
    virtual ~Check() = default;
    virtual QString id() const = 0;
    virtual QString name() const = 0;
    virtual void checkFile(const PoFile &file, QList<Issue> &issues) const;
    virtual void checkEntry(const PoFile &file, int index, QList<Issue> &issues) const = 0;
    virtual QString fixName() const;
    virtual QString fix(const PoFile &file, int index, int form) const;
};

using CheckList = std::vector<std::unique_ptr<Check>>;

CheckList defaultChecks(const Glossary *glossary = nullptr);
QList<Issue> runChecks(const PoFile &file, const CheckList &checks);
int applyFix(PoFile &file, const Check &check);
