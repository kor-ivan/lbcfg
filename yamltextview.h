#ifndef YAMLTEXTVIEW_H
#define YAMLTEXTVIEW_H

#include <QWidget>
#include <QTextEdit>

class YamlHighlighter;
class QAction;

class yamlTextView : public QWidget
{
    Q_OBJECT
public:
    explicit yamlTextView(QWidget *parent = nullptr);
    void setText(const QString& yaml);

    void scrollToLine(int lineNumber);
    QList<QAction*> textActions() const;
    QString text() const;
    void replacePlcBlock(int startLine, int endLine, const QString &newText);

signals:
    void TextChanged();
    void isReplaceComplete();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void showCustomContextMenu(const QPoint &pos);
    void createTextActions();
    void updateTextActionsState() const;
    QTextEdit *editor = nullptr;
    YamlHighlighter *highlighter = nullptr;
    QAction *toggleCommentAction = nullptr;
    QAction *undoAction = nullptr;
    QAction *redoAction = nullptr;
    QAction *cutAction = nullptr;
    QAction *copyAction = nullptr;
    QAction *pasteAction = nullptr;
    QAction *deleteAction = nullptr;
    QAction *selectAllAction = nullptr;
    QList<QAction*> persistentTextActions;
    void toggleComment();
};

#endif // YAMLTEXTVIEW_H
