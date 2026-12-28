#ifndef SOURCEFILEMANAGER_H
#define SOURCEFILEMANAGER_H

#include <QList>
#include <QString>
#include <QStringList>

class SourceFileManager
{
public:
    struct Entry {
        QString absolutePath;
        QString relativePath;
    };

    struct ScanResult {
        bool rootValid = false;
        QString rootPath;
        QString error;
        QList<Entry> files;
    };

    enum class ProgramFileState {
        Unknown,
        Available,
        Missing
    };

    SourceFileManager();
    explicit SourceFileManager(const QStringList &patterns);

    static QStringList defaultPatterns();

    void setPatterns(const QStringList &patterns);
    QStringList patterns() const;

    ScanResult scan(const QString &rootPath) const;

    QString resolveProgramPath(const QString &rootPath, const QString &file) const;
    ProgramFileState programFileState(const QString &rootPath, const QString &file) const;

private:
    bool matches(const QString &fileName) const;

    QStringList m_patterns;
    QStringList m_lowerPatterns;
};

#endif // SOURCEFILEMANAGER_H
