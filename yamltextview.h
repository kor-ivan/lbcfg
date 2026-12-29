#ifndef YAMLTEXTVIEW_H
#define YAMLTEXTVIEW_H

#include <QWidget>
#include <QTextEdit>

class YamlHighlighter;
class ExtractContextMenu;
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
    QTextEdit *editor = nullptr;
    YamlHighlighter *highlighter = nullptr;
    QAction *toggleCommentAction = nullptr;
    ExtractContextMenu *contextActions = nullptr;
    void toggleComment();
};

#endif // YAMLTEXTVIEW_H
