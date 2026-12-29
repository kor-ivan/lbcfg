#ifndef EXTRACTCONTEXTMENU_H
#define EXTRACTCONTEXTMENU_H

#include <QList>
#include <QObject>

class QAction;
class QMenu;
class QPlainTextEdit;
class QTextEdit;

class ExtractContextMenu : public QObject
{
    Q_OBJECT
public:
    explicit ExtractContextMenu(QTextEdit *editor, QObject *parent = nullptr);
    explicit ExtractContextMenu(QPlainTextEdit *editor, QObject *parent = nullptr);

    QList<QAction *> actions() const;
    void updateActionsState();

private:
    void extractActions(QMenu *menu);
    void appendSeparator();

    QTextEdit *textEdit = nullptr;
    QPlainTextEdit *plainTextEdit = nullptr;
    QList<QAction *> actionList;
    QAction *undoAction = nullptr;
    QAction *redoAction = nullptr;
    QAction *cutAction = nullptr;
    QAction *copyAction = nullptr;
    QAction *pasteAction = nullptr;
    QAction *deleteAction = nullptr;
    QAction *selectAllAction = nullptr;
};

#endif // EXTRACTCONTEXTMENU_H
