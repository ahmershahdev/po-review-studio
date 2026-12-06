#include "pofile.h"

#include <KLocalizedString>

#include <QFile>
#include <QRegularExpression>
#include <QSaveFile>

using namespace Qt::Literals::StringLiterals;

namespace
{
bool unquote(QStringView text, QString *out, QString *error)
{
    text = text.trimmed();
    if (text.size() < 2 || text.front() != u'"' || text.back() != u'"') {
        *error = i18n("Expected a quoted string.");
        return false;
    }
    text = text.sliced(1, text.size() - 2);
    for (qsizetype i = 0; i < text.size(); ++i) {
        const QChar c = text[i];
        if (c == u'"') {
            *error = i18n("Unescaped quote inside a string.");
            return false;
        }
        if (c != u'\\') {
            out->append(c);
            continue;
        }
        if (++i == text.size()) {
            *error = i18n("String ends with a backslash.");
            return false;
        }
        switch (text[i].unicode()) {
        case u'n':
            out->append(u'\n');
            break;
        case u't':
            out->append(u'\t');
            break;
        case u'r':
            out->append(u'\r');
            break;
        case u'"':
            out->append(u'"');
            break;
        case u'\\':
            out->append(u'\\');
            break;
        case u'a':
            out->append(QChar(0x07));
            break;
        case u'b':
            out->append(QChar(0x08));
            break;
        case u'f':
            out->append(QChar(0x0C));
            break;
        case u'v':
            out->append(QChar(0x0B));
            break;
        default:
            *error = i18n("Unknown escape sequence \\%1.", text[i]);
            return false;
        }
    }
    return true;
}

QString escape(QStringView text)
{
    QString result;
    result.reserve(text.size());
    for (const QChar c : text) {
        switch (c.unicode()) {
        case u'\\':
            result += u"\\\\"_s;
            break;
        case u'"':
            result += u"\\\""_s;
            break;
        case u'\n':
            result += u"\\n"_s;
            break;
        case u'\t':
            result += u"\\t"_s;
            break;
        case u'\r':
            result += u"\\r"_s;
            break;
        case 0x07:
            result += u"\\a"_s;
            break;
        case 0x08:
            result += u"\\b"_s;
            break;
        case 0x0B:
            result += u"\\v"_s;
            break;
        case 0x0C:
            result += u"\\f"_s;
            break;
        default:
            result += c;
        }
    }
    return result;
}

QStringList formatString(const QString &keyword, const QString &text)
{
    constexpr qsizetype width = 79;
    const qsizetype newline = text.indexOf(u'\n');
    const bool multiline = newline >= 0 && newline < text.size() - 1;
    const QString escaped = escape(text);
    if (!multiline && keyword.size() + 3 + escaped.size() <= width) {
        return {keyword + u" \""_s + escaped + u"\""_s};
    }

    QStringList lines{keyword + u" \"\""_s};
    qsizetype start = 0;
    while (start < text.size()) {
        const qsizetype end = text.indexOf(u'\n', start);
        const qsizetype next = end < 0 ? text.size() : end + 1;
        QString segment = escape(QStringView(text).sliced(start, next - start));
        while (segment.size() > width - 2) {
            qsizetype cut = segment.lastIndexOf(u' ', width - 3);
            if (cut <= 0) {
                cut = width - 3;
                qsizetype backslashes = 0;
                while (cut - backslashes >= 0 && segment.at(cut - backslashes) == u'\\') {
                    ++backslashes;
                }
                if (backslashes % 2 == 1) {
                    --cut;
                }
            }
            lines.append(u"\""_s + segment.left(cut + 1) + u"\""_s);
            segment = segment.mid(cut + 1);
        }
        lines.append(u"\""_s + segment + u"\""_s);
        start = next;
    }
    return lines;
}

qsizetype firstSpace(QStringView text)
{
    for (qsizetype i = 0; i < text.size(); ++i) {
        if (text[i] == u' ' || text[i] == u'\t') {
            return i;
        }
    }
    return -1;
}
}

QString languageCode(const QString &language)
{
    static const QRegularExpression separator(u"[_@-]"_s);
    return language.section(separator, 0, 0).trimmed().toLower();
}

bool PoFile::load(const QString &path)
{
    m_fileName = path;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        m_entries.clear();
        m_header.clear();
        m_pluralForms = -1;
        m_error = file.errorString();
        return false;
    }
    return parse(file.readAll());
}

bool PoFile::parse(const QByteArray &data)
{
    enum class Field { None, Context, Id, IdPlural, Str };

    m_entries.clear();
    m_header.clear();
    m_pluralForms = -1;
    m_error.clear();
    m_modified = false;
    m_bom = data.startsWith("\xEF\xBB\xBF");
    m_lines = QString::fromUtf8(m_bom ? data.sliced(3) : data).split(u'\n');
    m_crlf = !m_lines.isEmpty() && m_lines.constFirst().endsWith(u'\r');

    PoEntry entry;
    int segmentStart = 0;
    bool started = false;
    bool hasId = false;
    bool hasStr = false;
    Field field = Field::None;
    int form = 0;

    const auto flush = [&](int at) {
        if (hasId) {
            entry.rawBegin = segmentStart;
            entry.rawEnd = at;
            m_entries.append(entry);
            segmentStart = at;
        }
        entry = PoEntry();
        started = false;
        hasId = false;
        hasStr = false;
        field = Field::None;
    };
    const auto fail = [&](int lineNumber, const QString &message) {
        m_entries.clear();
        m_lines.clear();
        m_error = i18n("Line %1: %2", lineNumber, message);
        return false;
    };
    const auto begin = [&](int lineNumber) {
        if (!started) {
            started = true;
            entry.line = lineNumber;
        }
    };

    int lineNumber = 0;
    for (const QString &rawLine : std::as_const(m_lines)) {
        const int index = lineNumber++;
        QStringView line(rawLine);
        if (line.endsWith(u'\r')) {
            line.chop(1);
        }
        if (line.trimmed().isEmpty()) {
            if (hasId && !hasStr) {
                return fail(lineNumber, i18n("Entry has no msgstr."));
            }
            flush(index);
            continue;
        }
        line = line.trimmed();

        bool obsoleteLine = false;
        if (line.startsWith(u"#~")) {
            obsoleteLine = true;
            line = line.sliced(2).trimmed();
            if (line.startsWith(u'|')) {
                if (hasStr) {
                    flush(index);
                }
                begin(lineNumber);
                entry.previous.append(line.sliced(1).trimmed().toString());
                continue;
            }
            if (line.isEmpty()) {
                continue;
            }
        }

        if (line.startsWith(u'#')) {
            if (hasStr) {
                flush(index);
            } else if (hasId) {
                return fail(lineNumber, i18n("Entry has no msgstr."));
            }
            begin(lineNumber);
            field = Field::None;
            const QChar kind = line.size() > 1 ? line[1] : QChar(u' ');
            const QString body = line.sliced(qMin<qsizetype>(2, line.size())).trimmed().toString();
            switch (kind.unicode()) {
            case u'.':
                entry.extractedComments.append(body);
                break;
            case u':':
                entry.references.append(body.split(u' ', Qt::SkipEmptyParts));
                break;
            case u',':
                if (entry.flagsLine < 0) {
                    entry.flagsLine = index;
                }
                for (const QString &flag : body.split(u',', Qt::SkipEmptyParts)) {
                    entry.flags.append(flag.trimmed());
                }
                break;
            case u'|':
                if (entry.keywordLine < 0) {
                    entry.keywordLine = index;
                }
                entry.previous.append(body);
                break;
            default: {
                QStringView comment = line.sliced(1);
                if (comment.startsWith(u' ')) {
                    comment = comment.sliced(1);
                }
                entry.translatorComments.append(comment.toString());
                break;
            }
            }
            if (obsoleteLine) {
                entry.obsolete = true;
            }
            continue;
        }

        QString error;
        if (line.startsWith(u'"')) {
            QString *target = nullptr;
            switch (field) {
            case Field::Context:
                target = &entry.msgctxt;
                break;
            case Field::Id:
                target = &entry.msgid;
                break;
            case Field::IdPlural:
                target = &entry.msgidPlural;
                break;
            case Field::Str:
                target = &entry.msgstr[form];
                break;
            case Field::None:
                return fail(lineNumber, i18n("String without a keyword."));
            }
            if (!unquote(line, target, &error)) {
                return fail(lineNumber, error);
            }
            continue;
        }

        const qsizetype space = firstSpace(line);
        if (space < 0) {
            return fail(lineNumber, i18n("Expected a keyword followed by a string."));
        }
        const QStringView keyword = line.first(space);
        const QStringView value = line.sliced(space + 1);

        if (keyword == u"msgctxt" || keyword == u"msgid") {
            if (hasStr) {
                flush(index);
            } else if (hasId) {
                return fail(lineNumber, i18n("Entry has no msgstr."));
            }
            begin(lineNumber);
            if (entry.keywordLine < 0) {
                entry.keywordLine = index;
            }
            if (keyword == u"msgctxt") {
                if (entry.hasContext) {
                    return fail(lineNumber, i18n("Duplicate msgctxt."));
                }
                entry.hasContext = true;
                field = Field::Context;
                if (!unquote(value, &entry.msgctxt, &error)) {
                    return fail(lineNumber, error);
                }
            } else {
                hasId = true;
                field = Field::Id;
                if (!unquote(value, &entry.msgid, &error)) {
                    return fail(lineNumber, error);
                }
            }
        } else if (keyword == u"msgid_plural") {
            if (!hasId || hasStr || entry.plural) {
                return fail(lineNumber, i18n("Unexpected msgid_plural."));
            }
            entry.plural = true;
            field = Field::IdPlural;
            if (!unquote(value, &entry.msgidPlural, &error)) {
                return fail(lineNumber, error);
            }
        } else if (keyword == u"msgstr" || (keyword.startsWith(u"msgstr[") && keyword.endsWith(u']'))) {
            if (!hasId) {
                return fail(lineNumber, i18n("msgstr without msgid."));
            }
            form = 0;
            if (keyword != u"msgstr") {
                bool ok = false;
                form = keyword.sliced(7, keyword.size() - 8).toInt(&ok);
                if (!ok || form < 0 || form > 99) {
                    return fail(lineNumber, i18n("Invalid plural index in %1.", keyword.toString()));
                }
            }
            if (entry.msgstrLine < 0) {
                entry.msgstrLine = index;
            }
            if (entry.msgstr.size() <= form) {
                entry.msgstr.resize(form + 1);
            }
            hasStr = true;
            field = Field::Str;
            if (!unquote(value, &entry.msgstr[form], &error)) {
                return fail(lineNumber, error);
            }
        } else {
            return fail(lineNumber, i18n("Unknown keyword %1.", keyword.toString()));
        }
        if (obsoleteLine) {
            entry.obsolete = true;
        }
    }
    if (hasId && !hasStr) {
        return fail(lineNumber, i18n("Entry has no msgstr."));
    }
    flush(int(m_lines.size()));
    return readHeader();
}

bool PoFile::readHeader()
{
    for (const PoEntry &entry : std::as_const(m_entries)) {
        if (!entry.isHeader()) {
            continue;
        }
        const QStringList lines = entry.msgstr.value(0).split(u'\n', Qt::SkipEmptyParts);
        for (const QString &line : lines) {
            const qsizetype colon = line.indexOf(u':');
            if (colon > 0) {
                m_header.append({line.left(colon).trimmed(), line.mid(colon + 1).trimmed()});
            }
        }
        break;
    }

    static const QRegularExpression charsetRe(u"charset\\s*=\\s*([^\\s;]+)"_s, QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch charset = charsetRe.match(headerField(u"Content-Type"));
    if (charset.hasMatch()) {
        const QString name = charset.captured(1);
        if (name.compare(u"UTF-8", Qt::CaseInsensitive) != 0 && name != u"CHARSET") {
            m_entries.clear();
            m_error = i18n("Only UTF-8 files are supported; this file uses %1.", name);
            return false;
        }
    }

    static const QRegularExpression pluralRe(u"nplurals\\s*=\\s*(\\d+)"_s);
    const QRegularExpressionMatch plural = pluralRe.match(headerField(u"Plural-Forms"));
    if (plural.hasMatch()) {
        m_pluralForms = plural.captured(1).toInt();
    }
    return true;
}

bool PoFile::setTranslation(int index, int form, const QString &text)
{
    PoEntry &entry = m_entries[index];
    if (entry.isHeader() || entry.obsolete || form < 0 || (form > 0 && !entry.plural)) {
        return false;
    }
    if (entry.msgstr.size() <= form) {
        entry.msgstr.resize(form + 1);
    }
    if (entry.msgstr.at(form) == text) {
        return false;
    }
    entry.msgstr[form] = text;
    entry.modified = true;
    m_modified = true;
    return true;
}

bool PoFile::setFuzzy(int index, bool fuzzy)
{
    PoEntry &entry = m_entries[index];
    if (entry.isHeader() || entry.obsolete || entry.isFuzzy() == fuzzy) {
        return false;
    }
    if (fuzzy) {
        entry.flags.prepend(u"fuzzy"_s);
    } else {
        entry.flags.removeAll(u"fuzzy"_s);
    }
    entry.modified = true;
    m_modified = true;
    return true;
}

bool PoFile::isModified() const
{
    return m_modified;
}

QStringList PoFile::formatMsgstr(const PoEntry &entry) const
{
    if (!entry.plural) {
        return formatString(u"msgstr"_s, entry.msgstr.value(0));
    }
    QStringList lines;
    for (int form = 0; form < entry.msgstr.size(); ++form) {
        lines += formatString(u"msgstr[%1]"_s.arg(form), entry.msgstr.at(form));
    }
    return lines;
}

QByteArray PoFile::serialize() const
{
    const QString eol = m_crlf ? u"\r"_s : QString();
    QStringList out;
    out.reserve(m_lines.size());
    int cursor = 0;
    for (const PoEntry &entry : m_entries) {
        if (!entry.modified) {
            for (int i = entry.rawBegin; i < entry.rawEnd; ++i) {
                out.append(m_lines.at(i));
            }
        } else {
            const QString flagsLine = u"#, "_s + entry.flags.join(u", "_s) + eol;
            for (int i = entry.rawBegin; i < entry.msgstrLine; ++i) {
                if (i == entry.flagsLine) {
                    if (!entry.flags.isEmpty()) {
                        out.append(flagsLine);
                    }
                    continue;
                }
                if (i == entry.keywordLine && entry.flagsLine < 0 && !entry.flags.isEmpty()) {
                    out.append(flagsLine);
                }
                out.append(m_lines.at(i));
            }
            for (const QString &line : formatMsgstr(entry)) {
                out.append(line + eol);
            }
        }
        cursor = entry.rawEnd;
    }
    for (int i = cursor; i < m_lines.size(); ++i) {
        out.append(m_lines.at(i));
    }
    const QByteArray text = out.join(u'\n').toUtf8();
    return m_bom ? "\xEF\xBB\xBF" + text : text;
}

bool PoFile::save(const QString &path)
{
    const QString target = path.isEmpty() ? m_fileName : path;
    QSaveFile file(target);
    if (!file.open(QIODevice::WriteOnly) || file.write(serialize()) < 0 || !file.commit()) {
        m_error = file.errorString();
        return false;
    }
    m_fileName = target;
    m_modified = false;
    return true;
}

QString PoFile::errorString() const
{
    return m_error;
}

QString PoFile::fileName() const
{
    return m_fileName;
}

const QList<PoEntry> &PoFile::entries() const
{
    return m_entries;
}

QString PoFile::headerField(QStringView key) const
{
    for (const auto &field : m_header) {
        if (QStringView(field.first).compare(key, Qt::CaseInsensitive) == 0) {
            return field.second;
        }
    }
    return {};
}

QString PoFile::language() const
{
    return headerField(u"Language");
}

int PoFile::pluralFormCount() const
{
    return m_pluralForms;
}
