#include "progtextview.h"
#include <QAction>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QKeySequence>
#include <QMenu>
#include <QPlainTextEdit>
#include <QTextBlock>
#include <QTextStream>
#include <utility>
#include "extractcontextmenu.h"
#include "commandmanager.h"
#include "proghighlighter.h"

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

    highlighter = new ProgHighlighter(editor->document());

    toggleCommentAction = new QAction(tr("Закомментировать/Раскомментировать"), this);
    toggleCommentAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Slash));
    toggleCommentAction->setShortcutContext(Qt::WidgetWithChildrenShortcut);
    addAction(toggleCommentAction);
    connect(toggleCommentAction, &QAction::triggered, this, &ProgTextView::toggleComment);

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

ProgTextView::ProgramLanguage ProgTextView::detectLanguage(const QString &filePath)
{
    const QString suffix = QFileInfo(filePath).suffix().toLower();
    if (suffix == QLatin1String("c"))
        return ProgramLanguage::C;
    if (suffix == QLatin1String("st"))
        return ProgramLanguage::St;
    return ProgramLanguage::None;
}

void ProgTextView::applyLanguage(const QString &filePath)
{
    currentLanguage = detectLanguage(filePath);
    if (highlighter)
        highlighter->setLanguage(currentLanguage);
}

void ProgTextView::reloadHighlighterColors()
{
    if (highlighter)
        highlighter->reloadColors();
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
    applyLanguage(filePath);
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
    applyLanguage(filePath);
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

    if (toggleCommentAction) {
        menu.addSeparator();
        menu.addAction(toggleCommentAction);
    }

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

void ProgTextView::toggleComment()
{
    if (!editor || currentLanguage == ProgramLanguage::None)
        return;

    QTextCursor cursor = editor->textCursor();
    QTextDocument *doc = editor->document();

    const int selectionStart = cursor.selectionStart();
    const int selectionEnd = cursor.selectionEnd();

    QTextBlock startBlock = doc->findBlock(selectionStart);
    QTextBlock endBlock = doc->findBlock(selectionEnd);
    if (!startBlock.isValid() || !endBlock.isValid())
        return;

    if (cursor.hasSelection() && selectionEnd == endBlock.position() && startBlock != endBlock)
        endBlock = endBlock.previous();

    const int startLine = startBlock.blockNumber();
    const int endLine = endBlock.blockNumber();

    auto leadingSpaces = [](const QString &text) {
        int i = 0;
        while (i < text.length() && (text.at(i) == QLatin1Char(' ') || text.at(i) == QLatin1Char('\t')))
            ++i;
        return i;
    };

    auto trailingSpaces = [](const QString &text) {
        int i = text.length();
        while (i > 0 && (text.at(i - 1) == QLatin1Char(' ') || text.at(i - 1) == QLatin1Char('\t')))
            --i;
        return i;
    };

    auto isLineCommented = [&](const QString &text) {
        const int indent = leadingSpaces(text);
        const QString trimmed = text.mid(indent).trimmed();
        if (currentLanguage == ProgramLanguage::C)
            return trimmed.startsWith(QLatin1String("//"));
        return trimmed.startsWith(QLatin1String("(*")) && trimmed.endsWith(QLatin1String("*)"));
    };

    bool shouldComment = false;
    for (int i = startLine; i <= endLine; ++i) {
        const QTextBlock block = doc->findBlockByLineNumber(i);
        if (!block.isValid())
            continue;
        const QString trimmed = block.text().trimmed();
        if (!trimmed.isEmpty() && !isLineCommented(block.text())) {
            shouldComment = true;
            break;
        }
    }

    cursor.beginEditBlock();
    for (int i = endLine; i >= startLine; --i) {
        const QTextBlock block = doc->findBlockByLineNumber(i);
        if (!block.isValid())
            continue;

        const QString text = block.text();
        const QString trimmed = text.trimmed();
        if (trimmed.isEmpty())
            continue;

        const int indent = leadingSpaces(text);
        const int contentEnd = trailingSpaces(text);

        if (currentLanguage == ProgramLanguage::C) {
            if (shouldComment) {
                QTextCursor lineCursor(block);
                lineCursor.setPosition(block.position() + indent);
                lineCursor.insertText(QStringLiteral("// "));
            } else {
                const int markerLen = text.mid(indent, 3) == QLatin1String("// ")
                    ? 3
                    : (text.mid(indent, 2) == QLatin1String("//") ? 2 : 0);
                if (markerLen > 0) {
                    QTextCursor lineCursor(block);
                    lineCursor.setPosition(block.position() + indent);
                    lineCursor.setPosition(block.position() + indent + markerLen,
                                           QTextCursor::KeepAnchor);
                    lineCursor.removeSelectedText();
                }
            }
        } else {
            if (shouldComment) {
                QTextCursor lineCursor(block);
                lineCursor.setPosition(block.position() + contentEnd);
                lineCursor.insertText(QStringLiteral(" *)"));
                lineCursor.setPosition(block.position() + indent);
                lineCursor.insertText(QStringLiteral("(* "));
            } else {
                // Убираем "*)", затем "(*".
                const int closeStart = text.lastIndexOf(QLatin1String("*)"));
                if (closeStart >= indent) {
                    int removeStart = closeStart;
                    if (removeStart > indent && text.at(removeStart - 1) == QLatin1Char(' '))
                        --removeStart;
                    QTextCursor lineCursor(block);
                    lineCursor.setPosition(block.position() + removeStart);
                    lineCursor.setPosition(block.position() + closeStart + 2,
                                           QTextCursor::KeepAnchor);
                    lineCursor.removeSelectedText();
                }
                const QString updatedText = block.text();
                const int openStart = updatedText.indexOf(QLatin1String("(*"), indent);
                if (openStart >= 0) {
                    int removeLen = 2;
                    if (openStart + 2 < updatedText.length()
                        && updatedText.at(openStart + 2) == QLatin1Char(' ')) {
                        removeLen = 3;
                    }
                    QTextCursor lineCursor(block);
                    lineCursor.setPosition(block.position() + openStart);
                    lineCursor.setPosition(block.position() + openStart + removeLen,
                                           QTextCursor::KeepAnchor);
                    lineCursor.removeSelectedText();
                }
            }
        }
    }
    cursor.endEditBlock();
}

void ProgTextView::updateTitle()
{
    const QString baseName = documentName().isEmpty() ? tr("Программа") : documentName();
    setWindowTitle(isModified() ? QStringLiteral("* %1").arg(baseName) : baseName);
}
