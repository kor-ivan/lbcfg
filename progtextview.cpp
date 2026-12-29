#include "progtextview.h"
#include <QAction>
#include <QCloseEvent>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QMenu>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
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
    if (currentFilePath.isEmpty())
        return saveFileAs();
    return writeFile(currentFilePath);
}

bool ProgTextView::saveFileAs()
{
    const QString initialPath = currentFilePath.isEmpty() ? documentName : currentFilePath;
    const QString filePath = QFileDialog::getSaveFileName(
        this, tr("Сохранить программу как..."), initialPath,
        tr("Program Files (*.c *.st);;C Files (*.c);;ST Files (*.st);;All Files (*)"));
    if (filePath.isEmpty())
        return false;
    return writeFile(filePath);
}

bool ProgTextView::writeFile(const QString &filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::critical(this, tr("Ошибка"), tr("Не удалось сохранить файл"));
        return false;
    }
    QTextStream out(&file);
    out << editor->toPlainText();
    file.close();

    currentFilePath = filePath;
    documentName = QFileInfo(filePath).fileName();
    if (documentName.isEmpty())
        documentName = filePath;
    modified = false;
    updateTitle();
    if (contextActions)
        contextActions->updateActionsState();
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

void ProgTextView::closeEvent(QCloseEvent *event)
{
    if (!modified) {
        event->accept();
        return;
    }

    QMessageBox msgBox(this);
    msgBox.setIcon(QMessageBox::Question);
    msgBox.setWindowTitle(tr("Закрытие программы"));
    msgBox.setText(QString(tr("Программа \"%1\" была изменена."))
                       .arg(documentName.isEmpty() ? tr("Программа") : documentName));
    msgBox.setInformativeText(tr("Хотите сохранить изменения перед закрытием?"));

    QPushButton *saveButton = msgBox.addButton(tr("Сохранить"), QMessageBox::AcceptRole);
    QPushButton *discardButton = msgBox.addButton(tr("Закрыть без сохранения"), QMessageBox::DestructiveRole);
    QPushButton *cancelButton = msgBox.addButton(tr("Отмена"), QMessageBox::RejectRole);
    msgBox.setDefaultButton(cancelButton);
    msgBox.exec();

    if (msgBox.clickedButton() == saveButton) {
        if (saveFile())
            event->accept();
        else
            event->ignore();
    } else if (msgBox.clickedButton() == discardButton) {
        event->accept();
    } else {
        event->ignore();
    }
}

void ProgTextView::updateTitle()
{
    const QString baseName = documentName.isEmpty() ? tr("Программа") : documentName;
    setWindowTitle(modified ? QStringLiteral("* %1").arg(baseName) : baseName);
}
