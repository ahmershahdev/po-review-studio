#include "glossary.h"
#include "pofile.h"

#include <KLocalizedString>

#include <QFile>
#include <QXmlStreamReader>

using namespace Qt::Literals::StringLiterals;

namespace
{
QString xmlLanguage(const QXmlStreamAttributes &attributes)
{
    const QStringView lang = attributes.value(u"http://www.w3.org/XML/1998/namespace"_s, u"lang"_s);
    return languageCode((lang.isEmpty() ? attributes.value(u"lang"_s) : lang).toString());
}

QString withoutAccelerators(QString text)
{
    return text.remove(u'&');
}
}

bool Glossary::load(const QString &path)
{
    clear();
    m_fileName = path;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        m_error = file.errorString();
        return false;
    }

    QXmlStreamReader xml(&file);
    QList<QHash<QString, QStringList>> entries;
    QHash<QString, QStringList> current;
    QString currentLanguage;
    bool inEntry = false;
    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isStartElement()) {
            const QStringView name = xml.name();
            if (name == u"martif") {
                const QString language = xmlLanguage(xml.attributes());
                if (!language.isEmpty()) {
                    m_sourceLanguage = language;
                }
            } else if (name == u"termEntry") {
                inEntry = true;
                current.clear();
            } else if (name == u"langSet") {
                currentLanguage = xmlLanguage(xml.attributes());
            } else if (name == u"term" && inEntry) {
                const QString term = xml.readElementText(QXmlStreamReader::IncludeChildElements).trimmed();
                if (!term.isEmpty() && !currentLanguage.isEmpty()) {
                    current[currentLanguage].append(term);
                }
            }
        } else if (xml.isEndElement() && xml.name() == u"termEntry") {
            inEntry = false;
            entries.append(current);
        }
    }
    if (xml.hasError()) {
        m_error = i18n("Line %1: %2", xml.lineNumber(), xml.errorString());
        return false;
    }

    for (const auto &terms : std::as_const(entries)) {
        const QStringList sources = terms.value(m_sourceLanguage);
        if (sources.isEmpty() || terms.size() < 2) {
            continue;
        }
        Entry entry;
        entry.terms = terms;
        for (const QString &source : sources) {
            entry.patterns.append(QRegularExpression(u"(?<!\\w)"_s + QRegularExpression::escape(withoutAccelerators(source)) + u"(?:s|es)?(?!\\w)"_s,
                                                     QRegularExpression::CaseInsensitiveOption | QRegularExpression::UseUnicodePropertiesOption));
        }
        m_entries.append(entry);
    }
    return true;
}

void Glossary::clear()
{
    m_entries.clear();
    m_fileName.clear();
    m_error.clear();
    m_sourceLanguage = u"en"_s;
}

QString Glossary::errorString() const
{
    return m_error;
}

QString Glossary::fileName() const
{
    return m_fileName;
}

QString Glossary::sourceLanguage() const
{
    return m_sourceLanguage;
}

bool Glossary::isEmpty() const
{
    return m_entries.isEmpty();
}

int Glossary::size() const
{
    return int(m_entries.size());
}

QList<GlossaryTerm> Glossary::termsIn(const QString &text, const QString &language) const
{
    QList<GlossaryTerm> result;
    const QString code = languageCode(language);
    const QString plain = withoutAccelerators(text);
    for (const Entry &entry : m_entries) {
        const QStringList targets = entry.terms.value(code);
        if (targets.isEmpty()) {
            continue;
        }
        for (const QRegularExpression &pattern : entry.patterns) {
            if (pattern.match(plain).hasMatch()) {
                result.append({entry.terms.value(m_sourceLanguage).constFirst(), targets});
                break;
            }
        }
    }
    return result;
}
