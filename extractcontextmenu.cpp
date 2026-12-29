#include "extractcontextmenu.h"

#include <QAction>
#include <QHash>
#include <QMenu>
#include <QPlainTextEdit>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextEdit>

ExtractContextMenu::ExtractContextMenu(QTextEdit *editor, QObject *parent)
    : QObject(parent),
      textEdit(editor)
{
    if (!editor)
        return;

    QMenu *menu = editor->createStandardContextMenu();
    extractActions(menu);
    if (menu)
        menu->deleteLater();

    connect(editor, &QTextEdit::undoAvailable,
            this, &ExtractContextMenu::updateActionsState);
    connect(editor, &QTextEdit::redoAvailable,
            this, &ExtractContextMenu::updateActionsState);
    connect(editor, &QTextEdit::copyAvailable,
            this, &ExtractContextMenu::updateActionsState);
    connect(editor, &QTextEdit::selectionChanged,
            this, &ExtractContextMenu::updateActionsState);
    connect(editor, &QTextEdit::textChanged,
            this, &ExtractContextMenu::updateActionsState);

    updateActionsState();
}

ExtractContextMenu::ExtractContextMenu(QPlainTextEdit *editor, QObject *parent)
    : QObject(parent),
      plainTextEdit(editor)
{
    if (!editor)
        return;

    QMenu *menu = editor->createStandardContextMenu();
    extractActions(menu);
    if (menu)
        menu->deleteLater();

    connect(editor, &QPlainTextEdit::undoAvailable,
            this, &ExtractContextMenu::updateActionsState);
    connect(editor, &QPlainTextEdit::redoAvailable,
            this, &ExtractContextMenu::updateActionsState);
    connect(editor, &QPlainTextEdit::copyAvailable,
            this, &ExtractContextMenu::updateActionsState);
    connect(editor, &QPlainTextEdit::selectionChanged,
            this, &ExtractContextMenu::updateActionsState);
    connect(editor, &QPlainTextEdit::textChanged,
            this, &ExtractContextMenu::updateActionsState);

    updateActionsState();
}

QList<QAction *> ExtractContextMenu::actions() const
{
    return actionList;
}

void ExtractContextMenu::appendSeparator()
{
    QAction *separator = new QAction(this);
    separator->setSeparator(true);
    actionList.append(separator);
}

void ExtractContextMenu::extractActions(QMenu *menu)
{
    if (!menu)
        return;

    QHash<QString, QAction *> standardActions;
    const QList<QAction *> menuActions = menu->actions();
    for (QAction *action : menuActions) {
        if (!action || action->isSeparator() || action->menu())
            continue;
        const QString name = action->objectName();
        if (name == QLatin1String("edit-undo")
            || name == QLatin1String("edit-redo")
            || name == QLatin1String("edit-cut")
            || name == QLatin1String("edit-copy")
            || name == QLatin1String("edit-paste")
            || name == QLatin1String("edit-delete")
            || name == QLatin1String("select-all")) {
            standardActions.insert(name, action);
        }
    }

    auto takeAction = [this, &standardActions](const char *name) -> QAction * {
        QAction *action = standardActions.take(QString::fromLatin1(name));
        if (action)
            action->setParent(this);
        return action;
    };

    undoAction = takeAction("edit-undo");
    redoAction = takeAction("edit-redo");
    if (undoAction)
        actionList.append(undoAction);
    if (redoAction)
        actionList.append(redoAction);

    cutAction = takeAction("edit-cut");
    copyAction = takeAction("edit-copy");
    pasteAction = takeAction("edit-paste");
    deleteAction = takeAction("edit-delete");

    const int beforeEditGroup = actionList.size();
    if (cutAction)
        actionList.append(cutAction);
    if (copyAction)
        actionList.append(copyAction);
    if (pasteAction)
        actionList.append(pasteAction);
    if (deleteAction)
        actionList.append(deleteAction);
    if (beforeEditGroup > 0 && actionList.size() > beforeEditGroup) {
        QAction *separator = new QAction(this);
        separator->setSeparator(true);
        actionList.insert(beforeEditGroup, separator);
    }

    selectAllAction = takeAction("select-all");
    if (selectAllAction) {
        if (!actionList.isEmpty())
            appendSeparator();
        actionList.append(selectAllAction);
    }
}

void ExtractContextMenu::updateActionsState()
{
    QTextDocument *doc = nullptr;
    bool readOnly = false;
    bool hasSelection = false;
    bool canPaste = false;
    bool undoRedoEnabled = false;

    if (textEdit) {
        doc = textEdit->document();
        readOnly = textEdit->isReadOnly();
        hasSelection = textEdit->textCursor().hasSelection();
        canPaste = textEdit->canPaste();
        undoRedoEnabled = textEdit->isUndoRedoEnabled();
    } else if (plainTextEdit) {
        doc = plainTextEdit->document();
        readOnly = plainTextEdit->isReadOnly();
        hasSelection = plainTextEdit->textCursor().hasSelection();
        canPaste = plainTextEdit->canPaste();
        undoRedoEnabled = plainTextEdit->isUndoRedoEnabled();
    } else {
        return;
    }

    if (undoAction)
        undoAction->setEnabled(!readOnly && doc && undoRedoEnabled
                               && doc->availableUndoSteps() > 0);
    if (redoAction)
        redoAction->setEnabled(!readOnly && doc && undoRedoEnabled
                               && doc->availableRedoSteps() > 0);
    if (cutAction)
        cutAction->setEnabled(!readOnly && hasSelection);
    if (copyAction)
        copyAction->setEnabled(hasSelection);
    if (pasteAction)
        pasteAction->setEnabled(!readOnly && canPaste);
    if (deleteAction)
        deleteAction->setEnabled(!readOnly && hasSelection);
    if (selectAllAction)
        selectAllAction->setEnabled(doc && !doc->isEmpty());
}
