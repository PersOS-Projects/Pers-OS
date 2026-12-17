#pragma once

#include <QHash>
#include <QList>
#include <QRegularExpression>
#include <QString>
#include <QStringList>
#include <algorithm>

namespace StoreCatalog {

struct Package {
    QString repo, name, version, description, groups, installed, update;
    QString target() const { return repo + "/" + name; }
};

inline bool validName(const QString &name)
{
    static const QRegularExpression pattern(QStringLiteral("^[A-Za-z0-9][A-Za-z0-9@._+\\-]*$"));
    return pattern.match(name).hasMatch();
}

inline bool validRepo(const QString &name)
{
    static const QRegularExpression pattern(QStringLiteral("^[A-Za-z0-9][A-Za-z0-9._\\-]*$"));
    return pattern.match(name).hasMatch();
}

inline QList<Package> parseCatalog(const QString &text)
{
    // pacman -Ss emits a repository/name header followed by indented description.
    static const QRegularExpression header(QStringLiteral("^([^/\\s]+)/([^\\s]+)\\s+(\\S+)(?:\\s+(.*))?$"));
    QList<Package> out;
    QHash<QString, bool> seen;
    bool description = false;
    for (const auto &line : text.split('\n')) {
        const auto match = header.match(line);
        if (match.hasMatch()) {
            description = false;
            const auto repo = match.captured(1), name = match.captured(2);
            if (!validRepo(repo) || !validName(name) || seen.contains(name)) continue;
            seen.insert(name, true); // Preserve pacman's repository priority.
            out.append({repo, name, match.captured(3), {}, match.captured(4), {}, {}});
            description = true;
        } else if (description && !line.isEmpty() && line.front().isSpace()) {
            auto &desc = out.last().description;
            if (!desc.isEmpty()) desc += ' ';
            desc += line.trimmed();
        } else {
            description = false;
        }
    }
    return out;
}

inline QHash<QString, QString> parseInstalled(const QString &text)
{
    QHash<QString, QString> result;
    for (const auto &line : text.split('\n')) {
        const auto words = line.simplified().split(' ', Qt::SkipEmptyParts);
        if (words.size() == 2 && validName(words[0])) result.insert(words[0], words[1]);
    }
    return result;
}

inline QHash<QString, QString> parseUpdates(const QString &text)
{
    QHash<QString, QString> result;
    for (const auto &line : text.split('\n')) {
        const auto words = line.simplified().split(' ', Qt::SkipEmptyParts);
        if (words.size() == 4 && words[2] == "->" && validName(words[0]))
            result.insert(words[0], words[3]);
    }
    return result;
}

inline QList<Package> merge(QList<Package> catalog,
                            const QHash<QString, QString> &installed,
                            const QHash<QString, QString> &updates)
{
    QHash<QString, bool> found;
    for (auto &pkg : catalog) {
        found.insert(pkg.name, true);
        pkg.installed = installed.value(pkg.name);
        pkg.update = updates.value(pkg.name);
    }
    for (auto it = installed.cbegin(); it != installed.cend(); ++it) {
        if (!found.contains(it.key()))
            catalog.append({{}, it.key(), {}, "Installed locally", {}, it.value(), {}});
    }
    std::sort(catalog.begin(), catalog.end(), [](const Package &a, const Package &b) {
        return a.name.compare(b.name, Qt::CaseInsensitive) < 0;
    });
    return catalog;
}

inline int searchScore(const Package &pkg, const QString &query)
{
    // Literal search, no regular expressions or user-generated shell commands.
    const auto needle = query.simplified().toLower();
    if (needle.isEmpty()) return 1;
    const auto name = pkg.name.toLower();
    const auto desc = (pkg.description + " " + pkg.groups + " " + pkg.repo).toLower();
    if (name == needle) return 1000;
    if (name.startsWith(needle)) return 600;
    if (name.contains(needle)) return 300;
    int score = 0;
    for (const auto &term : needle.split(' ', Qt::SkipEmptyParts)) {
        if (name.contains(term)) score += 20;
        else if (desc.contains(term)) score += 5;
        else return 0;
    }
    return score;
}

inline QList<Package> search(const QList<Package> &catalog, const QString &query)
{
    QList<QPair<int, Package>> ranked;
    for (const auto &pkg : catalog) {
        const int score = searchScore(pkg, query);
        if (score) ranked.append({score, pkg});
    }
    std::stable_sort(ranked.begin(), ranked.end(), [](const auto &a, const auto &b) {
        return a.first > b.first;
    });
    QList<Package> result;
    result.reserve(ranked.size());
    for (const auto &entry : ranked) result.append(entry.second);
    return result;
}

// The pacman C locale uses the following interactive prompts. Match only a
// trailing prompt so a line in the earlier transaction log cannot enable input.
inline bool awaitingAnswer(const QString &tail)
{
    static const QRegularExpression prompt(
        QStringLiteral("(?:\\[[Yy]/[Nn]\\]|Enter a (?:selection|number) \\(default=[^)]*\\):)\\s*$"));
    return prompt.match(tail).hasMatch();
}

} // namespace StoreCatalog
