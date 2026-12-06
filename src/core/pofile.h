#pragma once

#include "poentry.h"

#include <QByteArray>
#include <QList>
#include <QPair>
#include <QString>

QString languageCode(const QString &language);

class PoFile
{
public:
    bool load(const QString &path);
    bool parse(const QByteArray &data);
    bool save(const QString &path = {});
    QByteArray serialize() const;

    bool setTranslation(int index, int form, const QString &text);
    bool setFuzzy(int index, bool fuzzy);
    bool isModified() const;

    QString errorString() const;
    QString fileName() const;
    const QList<PoEntry> &entries() const;

    QString headerField(QStringView key) const;
    QString language() const;
    int pluralFormCount() const;

private:
    bool readHeader();

    QStringList formatMsgstr(const PoEntry &entry) const;

    QList<PoEntry> m_entries;
    QStringList m_lines;
    bool m_crlf = false;
    bool m_bom = false;
    bool m_modified = false;
    QList<QPair<QString, QString>> m_header;
    QString m_fileName;
    QString m_error;
    int m_pluralForms = -1;
};
