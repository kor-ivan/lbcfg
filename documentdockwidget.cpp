#include "documentdockwidget.h"
#include <QCloseEvent>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QPushButton>
#include <QTextStream>

DocumentDockWidget::DocumentDockWidget(QWidget *parent)
    : QDockWidget(parent)
{
}

DocumentDockWidget::DocumentDockWidget(const QString &title, QWidget *parent)
    : QDockWidget(title, parent)
{
}

DocumentDockWidget::~DocumentDockWidget() = default;

bool DocumentDockWidget::saveFile()
{
    if (!prepareForSave())
        return false;

    if (currentFilePathValue.isEmpty())
        return saveFileAsImpl();

    return writeFile(currentFilePathValue);
}

bool DocumentDockWidget::saveFileAs()
{
    if (!prepareForSave())
        return false;

    return saveFileAsImpl();
}

bool DocumentDockWidget::isModified() const
{
    return modified;
}

QString DocumentDockWidget::displayName() const
{
    return documentNameValue;
}

QString DocumentDockWidget::getCurrentFilePath() const
{
    return currentFilePathValue;
}

void DocumentDockWidget::closeEvent(QCloseEvent *event)
{
    if (!isModified()) {
        event->accept();
        return;
    }

    QMessageBox msgBox(this);
    msgBox.setIcon(QMessageBox::Question);
    msgBox.setWindowTitle(closeDialogTitle());
    msgBox.setText(closeDialogText());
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

void DocumentDockWidget::setModified(bool modified)
{
    this->modified = modified;
}

QString DocumentDockWidget::documentName() const
{
    return documentNameValue;
}

void DocumentDockWidget::setDocumentName(const QString &name)
{
    documentNameValue = name;
}

void DocumentDockWidget::setCurrentFilePath(const QString &filePath)
{
    currentFilePathValue = filePath;
    onCurrentFilePathChanged(filePath);
}

bool DocumentDockWidget::prepareForSave()
{
    return true;
}

QString DocumentDockWidget::saveDialogStartPath() const
{
    return currentFilePathValue.isEmpty() ? displayName() : currentFilePathValue;
}

void DocumentDockWidget::onCurrentFilePathChanged(const QString &filePath)
{
    Q_UNUSED(filePath);
}

QString DocumentDockWidget::closeDialogTitle() const
{
    return tr("Закрытие документа");
}

QString DocumentDockWidget::closeDialogText() const
{
    return tr("Документ \"%1\" был изменён.").arg(displayName());
}

bool DocumentDockWidget::saveFileAsImpl()
{
    const QString filePath = QFileDialog::getSaveFileName(
        this, saveDialogTitle(), saveDialogStartPath(), saveDialogFilter());
    if (filePath.isEmpty())
        return false;

    return writeFile(filePath);
}

bool DocumentDockWidget::writeFile(const QString &filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::critical(this, tr("Ошибка"), tr("Не удалось сохранить файл"));
        return false;
    }

    const QString text = documentText();
    {
        QTextStream out(&file);
        out << text;
    }
    file.close();

    setCurrentFilePath(filePath);
    const QString fileName = QFileInfo(filePath).fileName();
    setDocumentName(fileName.isEmpty() ? filePath : fileName);
    setModified(false);
    onDocumentSaved(filePath, text);
    return true;
}
