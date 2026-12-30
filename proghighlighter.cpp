#include "proghighlighter.h"
#include "appsettings.h"

#include <QColor>

namespace {

enum BlockState {
    Normal = 0,
    InCComment = 1,
    InStComment = 2,
};

QTextCharFormat makeFormat(Qt::GlobalColor color, bool bold = false, bool italic = false)
{
    QTextCharFormat format;
    format.setForeground(QColor(color));
    if (bold)
        format.setFontWeight(QFont::Bold);
    if (italic)
        format.setFontItalic(true);
    return format;
}

} // namespace

ProgHighlighter::ProgHighlighter(QTextDocument *parent)
    : QSyntaxHighlighter(parent)
{
    buildCRules();
    buildStRules();
}

void ProgHighlighter::setLanguage(ProgTextView::ProgramLanguage language)
{
    if (currentLanguage == language)
        return;
    currentLanguage = language;
    rehighlight();
}

ProgTextView::ProgramLanguage ProgHighlighter::language() const
{
    return currentLanguage;
}

void ProgHighlighter::reloadColors()
{
    cRules.clear();
    stRules.clear();
    buildCRules();
    buildStRules();
    rehighlight();
}

void ProgHighlighter::buildCRules()
{
    const QTextCharFormat keywordFormat = makeFormat(
        static_cast<Qt::GlobalColor>(AppSettings::getColorCKeyword()), true);
    const QTextCharFormat typeFormat = makeFormat(
        static_cast<Qt::GlobalColor>(AppSettings::getColorCType()));
    const QTextCharFormat numberFormat = makeFormat(
        static_cast<Qt::GlobalColor>(AppSettings::getColorCNumber()));
    const QTextCharFormat stringFormat = makeFormat(
        static_cast<Qt::GlobalColor>(AppSettings::getColorCString()));
    const QTextCharFormat commentFormat = makeFormat(
        static_cast<Qt::GlobalColor>(AppSettings::getColorCComment()), false, true);
    const QTextCharFormat preprocessorFormat = makeFormat(
        static_cast<Qt::GlobalColor>(AppSettings::getColorCPreprocessor()), true);

    const QStringList keywords = {
        QStringLiteral("auto"), QStringLiteral("break"), QStringLiteral("case"),
        QStringLiteral("const"), QStringLiteral("continue"), QStringLiteral("default"),
        QStringLiteral("do"), QStringLiteral("else"), QStringLiteral("enum"),
        QStringLiteral("extern"), QStringLiteral("for"), QStringLiteral("goto"),
        QStringLiteral("if"), QStringLiteral("inline"), QStringLiteral("register"),
        QStringLiteral("restrict"), QStringLiteral("return"), QStringLiteral("sizeof"),
        QStringLiteral("static"), QStringLiteral("struct"), QStringLiteral("switch"),
        QStringLiteral("typedef"), QStringLiteral("union"), QStringLiteral("volatile"),
        QStringLiteral("while"), QStringLiteral("_Alignas"), QStringLiteral("_Alignof"),
        QStringLiteral("_Atomic"), QStringLiteral("_Bool"), QStringLiteral("_Complex"),
        QStringLiteral("_Generic"), QStringLiteral("_Imaginary"), QStringLiteral("_Noreturn"),
        QStringLiteral("_Static_assert"), QStringLiteral("_Thread_local"),
    };

    const QStringList types = {
        QStringLiteral("void"), QStringLiteral("char"), QStringLiteral("short"),
        QStringLiteral("int"), QStringLiteral("long"), QStringLiteral("float"),
        QStringLiteral("double"), QStringLiteral("signed"), QStringLiteral("unsigned"),
        QStringLiteral("bool"), QStringLiteral("size_t"), QStringLiteral("ssize_t"),
        QStringLiteral("int8_t"), QStringLiteral("int16_t"), QStringLiteral("int32_t"),
        QStringLiteral("int64_t"), QStringLiteral("uint8_t"), QStringLiteral("uint16_t"),
        QStringLiteral("uint32_t"), QStringLiteral("uint64_t"), QStringLiteral("intptr_t"),
        QStringLiteral("uintptr_t"),
    };

    const QString identifierWord = QStringLiteral("\\b");

    cRules.append({
        QRegularExpression(QStringLiteral("^\\s*#.*")),
        preprocessorFormat
    });
    cRules.append({
        QRegularExpression(identifierWord + QStringLiteral("(?:")
                           + keywords.join(QLatin1Char('|'))
                           + QStringLiteral(")\\b")),
        keywordFormat
    });
    cRules.append({
        QRegularExpression(identifierWord + QStringLiteral("(?:")
                           + types.join(QLatin1Char('|'))
                           + QStringLiteral(")\\b")),
        typeFormat
    });
    cRules.append({
        QRegularExpression(QStringLiteral(
            R"(\b(?:0[xX][0-9A-Fa-f']+|0[bB][01']+|\d[\d']*(?:\.\d*)?(?:[eE][+-]?\d+)?)[uUlLfF]*\b)")),
        numberFormat
    });
    cRules.append({
        QRegularExpression(QStringLiteral(R"("(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*')")),
        stringFormat
    });
    // Закрытый комментарий должен проверяться раньше открытого.
    cRules.append({
        QRegularExpression(QStringLiteral(R"(/\*[\s\S]*?\*/)")),
        commentFormat
    });
    cRules.append({
        QRegularExpression(QStringLiteral(R"(/\*.*$)")),
        commentFormat,
        InCComment
    });
    cRules.append({
        QRegularExpression(QStringLiteral("//.*")),
        commentFormat
    });
}

void ProgHighlighter::buildStRules()
{
    const QTextCharFormat keywordFormat = makeFormat(
        static_cast<Qt::GlobalColor>(AppSettings::getColorStKeyword()), true);
    const QTextCharFormat typeFormat = makeFormat(
        static_cast<Qt::GlobalColor>(AppSettings::getColorStType()));
    const QTextCharFormat numberFormat = makeFormat(
        static_cast<Qt::GlobalColor>(AppSettings::getColorStNumber()));
    const QTextCharFormat stringFormat = makeFormat(
        static_cast<Qt::GlobalColor>(AppSettings::getColorStString()));
    const QTextCharFormat commentFormat = makeFormat(
        static_cast<Qt::GlobalColor>(AppSettings::getColorStComment()), false, true);

    const QStringList keywords = {
        QStringLiteral("PROGRAM"), QStringLiteral("END_PROGRAM"),
        QStringLiteral("FUNCTION"), QStringLiteral("END_FUNCTION"),
        QStringLiteral("FUNCTION_BLOCK"), QStringLiteral("END_FUNCTION_BLOCK"),
        QStringLiteral("VAR"), QStringLiteral("VAR_INPUT"), QStringLiteral("VAR_OUTPUT"),
        QStringLiteral("VAR_IN_OUT"), QStringLiteral("VAR_GLOBAL"), QStringLiteral("VAR_TEMP"),
        QStringLiteral("VAR_EXTERNAL"), QStringLiteral("END_VAR"),
        QStringLiteral("CONSTANT"), QStringLiteral("RETAIN"), QStringLiteral("PERSISTENT"),
        QStringLiteral("AT"), QStringLiteral("TYPE"), QStringLiteral("END_TYPE"),
        QStringLiteral("STRUCT"), QStringLiteral("END_STRUCT"), QStringLiteral("ARRAY"),
        QStringLiteral("OF"), QStringLiteral("IF"), QStringLiteral("THEN"),
        QStringLiteral("ELSIF"), QStringLiteral("ELSE"), QStringLiteral("END_IF"),
        QStringLiteral("CASE"), QStringLiteral("END_CASE"), QStringLiteral("FOR"),
        QStringLiteral("TO"), QStringLiteral("BY"), QStringLiteral("DO"), QStringLiteral("END_FOR"),
        QStringLiteral("WHILE"), QStringLiteral("END_WHILE"), QStringLiteral("REPEAT"),
        QStringLiteral("UNTIL"), QStringLiteral("END_REPEAT"), QStringLiteral("EXIT"),
        QStringLiteral("CONTINUE"), QStringLiteral("RETURN"), QStringLiteral("AND"),
        QStringLiteral("OR"), QStringLiteral("XOR"), QStringLiteral("NOT"), QStringLiteral("MOD"),
        QStringLiteral("TRUE"), QStringLiteral("FALSE"),
    };

    const QStringList types = {
        QStringLiteral("BOOL"), QStringLiteral("BYTE"), QStringLiteral("WORD"),
        QStringLiteral("DWORD"), QStringLiteral("LWORD"), QStringLiteral("SINT"),
        QStringLiteral("INT"), QStringLiteral("DINT"), QStringLiteral("LINT"),
        QStringLiteral("USINT"), QStringLiteral("UINT"), QStringLiteral("UDINT"),
        QStringLiteral("ULINT"), QStringLiteral("REAL"), QStringLiteral("LREAL"),
        QStringLiteral("TIME"), QStringLiteral("DATE"), QStringLiteral("TOD"),
        QStringLiteral("DT"), QStringLiteral("STRING"), QStringLiteral("WSTRING"),
        QStringLiteral("TIME_OF_DAY"), QStringLiteral("DATE_AND_TIME"),
    };

    const QRegularExpression::PatternOptions caseInsensitive =
        QRegularExpression::CaseInsensitiveOption;

    // Типизированные литералы (T#5s, INT#10) имеют приоритет над ключевыми словами.
    stRules.append({
        QRegularExpression(QStringLiteral(
            R"(\b(?:[A-Za-z_]\w*#[\w.#]*|\d[\w.#]*))")),
        numberFormat
    });
    stRules.append({
        QRegularExpression(QStringLiteral("\\b(?:") + keywords.join(QLatin1Char('|'))
                           + QStringLiteral(")\\b"), caseInsensitive),
        keywordFormat
    });
    stRules.append({
        QRegularExpression(QStringLiteral("\\b(?:") + types.join(QLatin1Char('|'))
                           + QStringLiteral(")\\b"), caseInsensitive),
        typeFormat
    });
    stRules.append({
        QRegularExpression(QStringLiteral(R"('(?:\$[\s\S]|[^'$])*')")),
        stringFormat
    });
    // Закрытый комментарий должен проверяться раньше открытого.
    stRules.append({
        QRegularExpression(QStringLiteral(R"(\(\*[\s\S]*?\*\))")),
        commentFormat
    });
    stRules.append({
        QRegularExpression(QStringLiteral(R"(\(\*.*$)")),
        commentFormat,
        InStComment
    });
}

void ProgHighlighter::highlightBlock(const QString &text)
{
    const int previousState = previousBlockState();

    if (currentLanguage == ProgTextView::ProgramLanguage::C) {
        const int state = previousState == InCComment ? InCComment : Normal;
        highlightWithRules(text, state, InCComment, QStringLiteral("*/"), cRules);
    } else if (currentLanguage == ProgTextView::ProgramLanguage::St) {
        const int state = previousState == InStComment ? InStComment : Normal;
        highlightWithRules(text, state, InStComment, QStringLiteral("*)"), stRules);
    }
}

void ProgHighlighter::highlightWithRules(const QString &text, int state, int commentState,
                                         const QString &closeMarker,
                                         const QList<HighlightRule> &rules)
{
    const int length = text.length();
    int pos = 0;

    if (state == commentState) {
        const int end = text.indexOf(closeMarker);
        if (end < 0) {
            applyToken(0, length, rules.last().format);
            setCurrentBlockState(commentState);
            return;
        }
        applyToken(0, end + closeMarker.length(), rules.last().format);
        pos = end + closeMarker.length();
    }

    while (pos < length) {
        const HighlightRule *bestRule = nullptr;
        QRegularExpressionMatch bestMatch;
        int bestStart = -1;

        for (const HighlightRule &rule : rules) {
            const QRegularExpressionMatch match = rule.pattern.match(text, pos);
            if (!match.hasMatch())
                continue;
            const int start = match.capturedStart();
            if (bestStart < 0 || start < bestStart) {
                bestStart = start;
                bestRule = &rule;
                bestMatch = match;
            }
        }

        if (!bestRule)
            break;

        applyToken(bestStart, bestMatch.capturedLength(), bestRule->format);
        if (bestRule->openState != 0) {
            setCurrentBlockState(bestRule->openState);
            return;
        }
        pos = bestStart + bestMatch.capturedLength();
    }

    setCurrentBlockState(Normal);
}

void ProgHighlighter::applyToken(int start, int length, const QTextCharFormat &format)
{
    if (start >= 0 && length > 0)
        setFormat(start, length, format);
}
