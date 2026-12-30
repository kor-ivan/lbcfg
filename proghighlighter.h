#ifndef PROGHIGHLIGHTER_H
#define PROGHIGHLIGHTER_H

#include <QList>
#include <QRegularExpression>
#include <QSyntaxHighlighter>
#include <QTextCharFormat>

#include "progtextview.h"

class ProgHighlighter : public QSyntaxHighlighter
{
    Q_OBJECT
public:
    explicit ProgHighlighter(QTextDocument *parent = nullptr);

    void setLanguage(ProgTextView::ProgramLanguage language);
    ProgTextView::ProgramLanguage language() const;
    void reloadColors();

protected:
    void highlightBlock(const QString &text) override;

private:
    struct HighlightRule {
        QRegularExpression pattern;
        QTextCharFormat format;
        int openState = 0;
    };

    void buildCRules();
    void buildStRules();
    void highlightWithRules(const QString &text, int state, int commentState,
                            const QString &closeMarker, const QList<HighlightRule> &rules);
    void applyToken(int start, int length, const QTextCharFormat &format);

    ProgTextView::ProgramLanguage currentLanguage = ProgTextView::ProgramLanguage::None;
    QList<HighlightRule> cRules;
    QList<HighlightRule> stRules;
};

#endif // PROGHIGHLIGHTER_H
