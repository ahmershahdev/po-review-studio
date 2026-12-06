#pragma once

#include <QString>
#include <QStringList>

struct PoEntry {
    QStringList translatorComments;
    QStringList extractedComments;
    QStringList references;
    QStringList flags;
    QStringList previous;
    bool hasContext = false;
    QString msgctxt;
    QString msgid;
    bool plural = false;
    QString msgidPlural;
    QStringList msgstr;
    bool obsolete = false;
    int line = 0;
    int rawBegin = -1;
    int rawEnd = -1;
    int flagsLine = -1;
    int keywordLine = -1;
    int msgstrLine = -1;
    bool modified = false;

    bool isHeader() const
    {
        return !hasContext && msgid.isEmpty() && !obsolete;
    }

    bool hasFlag(QStringView flag) const
    {
        for (const QString &f : flags) {
            if (f == flag) {
                return true;
            }
        }
        return false;
    }

    bool isFuzzy() const
    {
        return hasFlag(u"fuzzy");
    }

    bool isUntranslated() const
    {
        for (const QString &s : msgstr) {
            if (!s.isEmpty()) {
                return false;
            }
        }
        return true;
    }

    QString sourceForForm(int form) const
    {
        return form > 0 && plural ? msgidPlural : msgid;
    }
};
