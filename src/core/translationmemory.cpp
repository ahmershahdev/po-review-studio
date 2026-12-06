#include "translationmemory.h"
#include "pofile.h"

#include <QDirIterator>
#include <QRegularExpression>

#include <algorithm>

using namespace Qt::Literals::StringLiterals;

namespace
{
QStringList tokenize(const QString &text)
{
    static const QRegularExpression separators(u"[^\\w]+"_s, QRegularExpression::UseUnicodePropertiesOption);
    QString plain = text.toLower();
    plain.remove(u'&');
    return plain.split(separators, Qt::SkipEmptyParts);
}

int wordDistance(const QStringList &a, const QStringList &b)
{
    QList<int> previous(b.size() + 1);
    QList<int> current(b.size() + 1);
    for (int j = 0; j <= b.size(); ++j) {
        previous[j] = j;
    }
    for (int i = 1; i <= a.size(); ++i) {
        current[0] = i;
        for (int j = 1; j <= b.size(); ++j) {
            const int substitution = previous[j - 1] + (a.at(i - 1) == b.at(j - 1) ? 0 : 1);
            current[j] = std::min({previous[j] + 1, current[j - 1] + 1, substitution});
        }
        std::swap(previous, current);
    }
    return previous[b.size()];
}
}

void TranslationMemory::clear()
{
    m_units.clear();
    m_exact.clear();
    m_wordIndex.clear();
    m_seen.clear();
}

int TranslationMemory::addFile(const PoFile &file, const QString &origin)
{
    int added = 0;
    for (const PoEntry &entry : file.entries()) {
        if (entry.isHeader() || entry.obsolete || entry.isFuzzy()) {
            continue;
        }
        const QString translation = entry.msgstr.value(0);
        if (translation.isEmpty()) {
            continue;
        }
        const QString key = entry.msgid + QChar(0x1F) + translation;
        if (m_seen.contains(key)) {
            continue;
        }
        m_seen.insert(key);

        const int id = int(m_units.size());
        Unit unit{entry.msgid, translation, origin, tokenize(entry.msgid)};
        m_exact[unit.source].append(id);
        QSet<QString> unique(unit.words.cbegin(), unit.words.cend());
        for (const QString &word : std::as_const(unique)) {
            m_wordIndex[word].append(id);
        }
        m_units.append(unit);
        ++added;
    }
    return added;
}

int TranslationMemory::loadDirectory(const QString &path, const QString &language)
{
    const QString code = languageCode(language);
    QStringList paths;
    QDirIterator it(path, {u"*.po"_s}, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        paths.append(it.next());
    }
    paths.sort();

    int files = 0;
    for (const QString &filePath : std::as_const(paths)) {
        PoFile file;
        if (file.load(filePath) && languageCode(file.language()) == code) {
            addFile(file, filePath);
            ++files;
        }
    }
    return files;
}

QList<TmMatch> TranslationMemory::lookup(const QString &source, int limit, int minScore) const
{
    QList<TmMatch> matches;
    QSet<int> used;
    for (const int id : m_exact.value(source)) {
        const Unit &unit = m_units.at(id);
        matches.append({unit.source, unit.translation, unit.origin, 100});
        used.insert(id);
    }

    const QStringList words = tokenize(source);
    if (!words.isEmpty()) {
        QHash<int, int> overlap;
        const QSet<QString> unique(words.cbegin(), words.cend());
        for (const QString &word : unique) {
            for (const int id : m_wordIndex.value(word)) {
                ++overlap[id];
            }
        }
        QList<QPair<int, int>> candidates;
        for (auto it = overlap.cbegin(); it != overlap.cend(); ++it) {
            if (!used.contains(it.key())) {
                candidates.append({it.value(), it.key()});
            }
        }
        std::sort(candidates.begin(), candidates.end(), [](const auto &a, const auto &b) {
            return a.first != b.first ? a.first > b.first : a.second < b.second;
        });
        candidates = candidates.mid(0, 300);

        QList<TmMatch> fuzzy;
        for (const auto &candidate : std::as_const(candidates)) {
            const Unit &unit = m_units.at(candidate.second);
            const qsizetype longest = std::max(words.size(), unit.words.size());
            int score = int(100 * (longest - wordDistance(words, unit.words)) / longest);
            if (score == 100) {
                score = 99;
            }
            if (score >= minScore) {
                fuzzy.append({unit.source, unit.translation, unit.origin, score});
            }
        }
        std::stable_sort(fuzzy.begin(), fuzzy.end(), [](const TmMatch &a, const TmMatch &b) {
            return a.score > b.score;
        });
        matches += fuzzy;
    }

    QList<TmMatch> result;
    QSet<QString> translations;
    for (const TmMatch &match : std::as_const(matches)) {
        if (translations.contains(match.translation)) {
            continue;
        }
        translations.insert(match.translation);
        result.append(match);
        if (result.size() == limit) {
            break;
        }
    }
    return result;
}

int TranslationMemory::size() const
{
    return int(m_units.size());
}
