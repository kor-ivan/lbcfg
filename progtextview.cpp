#include "progtextview.h"
#include <QAction>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QMenu>
#include <QPlainTextEdit>
#include <QTextStream>
#include <utility>
#include "extractcontextmenu.h"
#include "commandmanager.h"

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

    contextActions = new ExtractContextMenu(editor, this);
    updateTitle();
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
    if (contextActions)
        contextActions->updateActionsState();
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
    if (!contextActions)
        return {};
    contextActions->updateActionsState();
    return contextActions->actions();
}

void ProgTextView::showCustomContextMenu(const QPoint &pos)
{
    if (!contextActions)
        return;
    contextActions->updateActionsState();
    QMenu menu(this);
    auto actions = contextActions->actions();
    for (QAction *action : std::as_const(actions))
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
