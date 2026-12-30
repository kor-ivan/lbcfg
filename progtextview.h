#ifndef PROGTEXTVIEW_H
#define PROGTEXTVIEW_H

#include "documentdockwidget.h"

class ExtractContextMenu;
class ProgHighlighter;
class QAction;
class QPlainTextEdit;
class QPoint;

class ProgTextView : public DocumentDockWidget
{
    Q_OBJECT
public:
    enum class ProgramLanguage {
        None,
        C,
        St
    };

    explicit ProgTextView(const QString& name, QWidget *parent = nullptr);

    static ProgramLanguage detectLanguage(const QString &filePath);
    void reloadHighlighterColors();
    bool openFile(const QString &filePath);
    QList<QAction*> textActions() const override;

protected:
    QString saveDialogTitle() const override;
    QString saveDialogFilter() const override;
    QString documentText() const override;
    void onDocumentSaved(const QString &filePath, const QString &text) override;
    QString closeDialogTitle() const override;
    QString closeDialogText() const override;

private:
    void showCustomContextMenu(const QPoint &pos);
    void updateTitle();
    void applyLanguage(const QString &filePath);
    void toggleComment();
    QPlainTextEdit *editor = nullptr;
    ProgHighlighter *highlighter = nullptr;
    QAction *toggleCommentAction = nullptr;
    ProgramLanguage currentLanguage = ProgramLanguage::None;
    QString originalText;
    ExtractContextMenu *contextActions = nullptr;
};

#endif // PROGTEXTVIEW_H
