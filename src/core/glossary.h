#pragma once

#include <QHash>
#include <QList>
#include <QRegularExpression>
#include <QString>
#include <QStringList>

struct GlossaryTerm {
    QString source;
    QStringList targets;
};

class Glossary
{
public:
    bool load(const QString &path);
    void clear();

    QString errorString() const;
    QString fileName() const;
    QString sourceLanguage() const;
    bool isEmpty() const;
    int size() const;

    QList<GlossaryTerm> termsIn(const QString &text, const QString &language) const;

private:
    struct Entry {
        QHash<QString, QStringList> terms;
        QList<QRegularExpression> patterns;
    };

    QList<Entry> m_entries;
    QString m_fileName;
    QString m_error;
    QString m_sourceLanguage = QStringLiteral("en");
};
