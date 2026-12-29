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
    : DocumentDockWidget(name, parent)
{
    setDocumentName(name);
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
        const bool nowModified = editor->toPlainText() != originalText;
        if (nowModified != isModified()) {
            setModified(nowModified);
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

    editor->blockSignals(true);
    editor->setPlainText(text);
    editor->blockSignals(false);

    setCurrentFilePath(filePath);
    QString fileName = QFileInfo(filePath).fileName();
    if (fileName.isEmpty())
        fileName = filePath;
    setDocumentName(fileName);
    originalText = editor->toPlainText();

    setModified(false);
    updateTitle();
    if (contextActions)
        contextActions->updateActionsState();
    return true;
}

QString ProgTextView::saveDialogTitle() const
{
    return tr("Сохранить программу как...");
}

QString ProgTextView::saveDialogFilter() const
{
    return tr("Program Files (*.c *.st);;C Files (*.c);;ST Files (*.st);;All Files (*)");
}

QString ProgTextView::documentText() const
{
    return editor->toPlainText();
}

void ProgTextView::onDocumentSaved(const QString &filePath, const QString &text)
{
    Q_UNUSED(filePath);
    originalText = text;
    if (contextActions)
        contextActions->updateActionsState();
    updateTitle();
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

QString ProgTextView::closeDialogTitle() const
{
    return tr("Закрытие программы");
}

QString ProgTextView::closeDialogText() const
{
    return tr("Программа \"%1\" была изменена.")
        .arg(documentName().isEmpty() ? tr("Программа") : documentName());
}

void ProgTextView::updateTitle()
{
    const QString baseName = documentName().isEmpty() ? tr("Программа") : documentName();
    setWindowTitle(isModified() ? QStringLiteral("* %1").arg(baseName) : baseName);
}
