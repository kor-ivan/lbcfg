#include "sourcefilemanager.h"

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>

#include <algorithm>

SourceFileManager::SourceFileManager()
    : SourceFileManager(defaultPatterns())
{
}

SourceFileManager::SourceFileManager(const QStringList &patterns)
{
    setPatterns(patterns);
}

QStringList SourceFileManager::defaultPatterns()
{
    return {QStringLiteral("*.c"), QStringLiteral("*.st")};
}

void SourceFileManager::setPatterns(const QStringList &patterns)
{
    m_patterns.clear();
    m_lowerPatterns.clear();

    for (const QString &pattern : patterns) {
        const QString trimmed = pattern.trimmed();
        if (trimmed.isEmpty())
            continue;
        m_patterns.append(trimmed);
        m_lowerPatterns.append(trimmed.toLower());
    }
}

QStringList SourceFileManager::patterns() const
{
    return m_patterns;
}

SourceFileManager::ScanResult SourceFileManager::scan(const QString &rootPath) const
{
    ScanResult result;
    result.rootPath = rootPath;

    if (rootPath.trimmed().isEmpty()) {
        result.error = QStringLiteral("root path is empty");
        return result;
    }

    const QFileInfo rootInfo(rootPath);
    if (!rootInfo.exists()) {
        result.error = QStringLiteral("root directory does not exist");
        return result;
    }
    if (!rootInfo.isDir()) {
        result.error = QStringLiteral("root path is not a directory");
        return result;
    }

    const QString absoluteRoot = QDir::cleanPath(rootInfo.absoluteFilePath());
    result.rootPath = absoluteRoot;

    const QDir rootDir(absoluteRoot);
    QDirIterator it(absoluteRoot, QDir::Files | QDir::NoDotAndDotDot,
                    QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString absolutePath = QDir::cleanPath(it.next());
        if (!matches(QFileInfo(absolutePath).fileName()))
            continue;

        Entry entry;
        entry.absolutePath = absolutePath;
        entry.relativePath = QDir::fromNativeSeparators(rootDir.relativeFilePath(absolutePath));
        result.files.append(entry);
    }

    std::sort(result.files.begin(), result.files.end(),
              [](const Entry &left, const Entry &right) {
                  const int caseInsensitive = QString::compare(left.relativePath, right.relativePath,
                                                               Qt::CaseInsensitive);
                  if (caseInsensitive != 0)
                      return caseInsensitive < 0;
                  return QString::compare(left.relativePath, right.relativePath,
                                          Qt::CaseSensitive) < 0;
              });

    result.rootValid = true;
    return result;
}

QString SourceFileManager::resolveProgramPath(const QString &rootPath, const QString &file) const
{
    if (file.isEmpty())
        return rootPath.isEmpty() ? QString() : QDir::cleanPath(rootPath);
    if (QDir::isAbsolutePath(file))
        return QDir::cleanPath(file);
    if (rootPath.isEmpty())
        return QDir::cleanPath(file);

    return QDir::cleanPath(QDir(rootPath).filePath(file));
}

SourceFileManager::ProgramFileState SourceFileManager::programFileState(const QString &rootPath,
                                                                        const QString &file) const
{
    if (file.trimmed().isEmpty())
        return ProgramFileState::Missing;
    if (!QDir::isAbsolutePath(file) && rootPath.trimmed().isEmpty())
        return ProgramFileState::Unknown;

    const QString fullPath = resolveProgramPath(rootPath, file);
    return QFileInfo(fullPath).isFile() ? ProgramFileState::Available
                                        : ProgramFileState::Missing;
}

bool SourceFileManager::matches(const QString &fileName) const
{
    if (m_lowerPatterns.isEmpty())
        return false;
    return QDir::match(m_lowerPatterns, fileName.toLower());
}
