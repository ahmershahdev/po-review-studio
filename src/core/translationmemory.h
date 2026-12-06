#pragma once

#include <QHash>
#include <QList>
#include <QSet>
#include <QString>
#include <QStringList>

class PoFile;

struct TmMatch {
    QString source;
    QString translation;
    QString origin;
    int score = 0;
};

class TranslationMemory
{
public:
    void clear();
    int addFile(const PoFile &file, const QString &origin);
    int loadDirectory(const QString &path, const QString &language);

    QList<TmMatch> lookup(const QString &source, int limit = 5, int minScore = 60) const;
    int size() const;

private:
    struct Unit {
        QString source;
        QString translation;
        QString origin;
        QStringList words;
    };

    QList<Unit> m_units;
    QHash<QString, QList<int>> m_exact;
    QHash<QString, QList<int>> m_wordIndex;
    QSet<QString> m_seen;
};
