#include "progtextview.h"
#include <QAction>
#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QKeySequence>
#include <QMenu>
#include <QPlainTextEdit>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextStream>
#include <utility>
#include "commandmanager.h"

namespace {
QString standardActionText(const QString &text, QKeySequence::StandardKey key)
{
    if (QCoreApplication::testAttribute(Qt::AA_DontShowShortcutsInContextMenus))
        return text;
    return text + QLatin1Char('\t') + QKeySequence(key).toString(QKeySequence::NativeText);
}
}

ProgTextView::ProgTextView(const QString &name, QWidget *parent)
    : DocumentDockWidget(name, parent),
      documentName(name)
{
    editor = new QPlainTextEdit;
    QFont font(QStringLiteral("Courier New"));
    font.setStyleHint(QFont::Monospace);
    font.setFixedPitch(true);
    editor->setFont(font);
    setWidget(editor);

    editor->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(editor, &QPlainTextEdit::customContextMenuRequested,
            this, &ProgTextView::showCustomContextMenu);
    connect(editor, &QPlainTextEdit::textChanged, this, [this]() {
        if (!modified) {
            modified = true;
            updateTitle();
        }
    });

    createTextActions();
    updateTitle();
}

void ProgTextView::createTextActions()
{
    auto addTextAction = [this](const QString &text, QKeySequence::StandardKey key,
                                const char *objectName, void (QPlainTextEdit::*slot)()) {
        QAction *action = new QAction(standardActionText(text, key), this);
        action->setObjectName(QLatin1String(objectName));
        connect(action, &QAction::triggered, editor, slot);
        persistentTextActions.append(action);
        return action;
    };
    auto addSeparator = [this]() {
        QAction *separator = new QAction(this);
        separator->setSeparator(true);
        persistentTextActions.append(separator);
    };

    undoAction = addTextAction(
        QCoreApplication::translate("QWidgetTextControl", "&Undo"),
        QKeySequence::Undo, "edit-undo", &QPlainTextEdit::undo);
    redoAction = addTextAction(
        QCoreApplication::translate("QWidgetTextControl", "&Redo"),
        QKeySequence::Redo, "edit-redo", &QPlainTextEdit::redo);
    addSeparator();
    cutAction = addTextAction(
        QCoreApplication::translate("QWidgetTextControl", "Cu&t"),
        QKeySequence::Cut, "edit-cut", &QPlainTextEdit::cut);
    copyAction = addTextAction(
        QCoreApplication::translate("QWidgetTextControl", "&Copy"),
        QKeySequence::Copy, "edit-copy", &QPlainTextEdit::copy);
    pasteAction = addTextAction(
        QCoreApplication::translate("QWidgetTextControl", "&Paste"),
        QKeySequence::Paste, "edit-paste", &QPlainTextEdit::paste);

    deleteAction = new QAction(
        QCoreApplication::translate("QWidgetTextControl", "Delete"), this);
    deleteAction->setObjectName(QStringLiteral("edit-delete"));
    connect(deleteAction, &QAction::triggered, this, [this]() {
        QTextCursor cursor = editor->textCursor();
        if (cursor.hasSelection())
            cursor.removeSelectedText();
    });
    persistentTextActions.append(deleteAction);

    addSeparator();
    selectAllAction = addTextAction(
        QCoreApplication::translate("QWidgetTextControl", "Select All"),
        QKeySequence::SelectAll, "select-all", &QPlainTextEdit::selectAll);

    connect(editor, &QPlainTextEdit::undoAvailable, this, [this](bool) { updateTextActionsState(); });
    connect(editor, &QPlainTextEdit::redoAvailable, this, [this](bool) { updateTextActionsState(); });
    connect(editor, &QPlainTextEdit::copyAvailable, this, [this](bool) { updateTextActionsState(); });
    connect(editor, &QPlainTextEdit::selectionChanged, this, [this]() { updateTextActionsState(); });
    connect(editor, &QPlainTextEdit::textChanged, this, [this]() { updateTextActionsState(); });

    updateTextActionsState();
}

void ProgTextView::updateTextActionsState() const
{
    if (!editor)
        return;

    const bool readOnly = editor->isReadOnly();
    const bool hasSelection = editor->textCursor().hasSelection();
    QTextDocument *doc = editor->document();

    if (undoAction)
        undoAction->setEnabled(!readOnly && editor->isUndoRedoEnabled()
                               && doc && doc->availableUndoSteps() > 0);
    if (redoAction)
        redoAction->setEnabled(!readOnly && editor->isUndoRedoEnabled()
                               && doc && doc->availableRedoSteps() > 0);
    if (cutAction)
        cutAction->setEnabled(!readOnly && hasSelection);
    if (copyAction)
        copyAction->setEnabled(hasSelection);
    if (pasteAction)
        pasteAction->setEnabled(!readOnly && editor->canPaste());
    if (deleteAction)
        deleteAction->setEnabled(!readOnly && hasSelection);
    if (selectAllAction)
        selectAllAction->setEnabled(doc && !doc->isEmpty());
}

bool ProgTextView::openFile(const QString &filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return false;

    QTextStream in(&file);
    const QString text = in.readAll();

    currentFilePath = filePath;
    documentName = QFileInfo(filePath).fileName();
    if (documentName.isEmpty())
        documentName = filePath;

    editor->blockSignals(true);
    editor->setPlainText(text);
    editor->blockSignals(false);

    modified = false;
    updateTitle();
    updateTextActionsState();
    return true;
}

bool ProgTextView::saveFile()
{
    return true;
}

bool ProgTextView::saveFileAs()
{
    return true;
}

bool ProgTextView::isModified() const
{
    return modified;
}

QString ProgTextView::displayName() const
{
    return documentName;
}

QList<QAction *> ProgTextView::textActions() const
{
    updateTextActionsState();
    return persistentTextActions;
}

void ProgTextView::showCustomContextMenu(const QPoint &pos)
{
    updateTextActionsState();
    QMenu menu(this);
    for (QAction *action : std::as_const(persistentTextActions))
        menu.addAction(action);

    QAction *saveAction = CommandManager::instance()->getSaveAction();
    QAction *saveAsAction = CommandManager::instance()->getSaveAsAction();
    if (saveAction || saveAsAction) {
        menu.addSeparator();
        if (saveAction)
            menu.addAction(saveAction);
        if (saveAsAction)
            menu.addAction(saveAsAction);
    }

    menu.exec(editor->mapToGlobal(pos));
}

void ProgTextView::updateTitle()
{
    const QString baseName = documentName.isEmpty() ? tr("Программа") : documentName;
    setWindowTitle(modified ? QStringLiteral("* %1").arg(baseName) : baseName);
}
