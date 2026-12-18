#pragma once
#include <QString>
#include <QRegularExpression>
#include <QStringList>

// Commits only stable, linguistically plausible clauses. A full utterance is
// flushed at Whisper's utterance boundary. This prevents sending every changing partial
// hypothesis to the online translator.
class SemanticChunker {
public:
    void update(const QString &hypothesis, qint64 nowMs) {
        const QString value = hypothesis.trimmed();
        if (value != hypothesis_) {
            hypothesis_ = value;
            changedAtMs_ = nowMs;
        }
    }

    QString takeReadyChunk(qint64 nowMs, bool endpoint) {
        if (hypothesis_.isEmpty()) return {};
        QString remaining = hypothesis_;
        if (!committed_.isEmpty()) {
            if (!remaining.startsWith(committed_)) return {};
            remaining.remove(0, committed_.size());
            remaining = remaining.trimmed();
        }
        if (remaining.isEmpty()) {
            if (endpoint) reset();
            return {};
        }

        int boundary = -1;
        static const QRegularExpression punctuation(QStringLiteral("[.!?。？！,，;；:]"));
        auto it = punctuation.globalMatch(remaining);
        while (it.hasNext()) {
            const auto m = it.next();
            if (m.capturedStart() >= 3 && enoughContent(remaining.left(m.capturedEnd()))) { boundary = m.capturedEnd(); break; }
        }

        QString chunk;
        if (boundary > 0) {
            chunk = remaining.left(boundary).trimmed();
        } else if (endpoint) {
            chunk = remaining;
        } else if (nowMs - changedAtMs_ >= 950 && isSafeClauseEnd(remaining) && enoughContent(remaining)) {
            chunk = remaining;
        }

        if (chunk.isEmpty()) return {};
        if (!committed_.isEmpty()) committed_ += QLatin1Char(' ');
        committed_ += chunk;
        if (endpoint) reset();
        return chunk;
    }

    void reset() {
        hypothesis_.clear();
        committed_.clear();
        changedAtMs_ = 0;
    }

private:
    static bool enoughContent(const QString &text) {
        const QStringList words = text.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
        return words.size() >= 4 || text.size() >= 12;
    }

    static bool isSafeClauseEnd(const QString &text) {
        const QString s = text.trimmed().toLower();
        static const QStringList incomplete = {
            // Korean particles/connectives that usually require following material
            QStringLiteral("은"), QStringLiteral("는"), QStringLiteral("이"), QStringLiteral("가"),
            QStringLiteral("을"), QStringLiteral("를"), QStringLiteral("에"), QStringLiteral("에서"),
            QStringLiteral("로"), QStringLiteral("으로"), QStringLiteral("와"), QStringLiteral("과"),
            QStringLiteral("하고"), QStringLiteral("의"), QStringLiteral("까지"), QStringLiteral("부터"),
            QStringLiteral("보다"), QStringLiteral("는데"), QStringLiteral("지만"), QStringLiteral("고"),
            QStringLiteral("면"), QStringLiteral("서"), QStringLiteral("니까"), QStringLiteral("려고"),
            QStringLiteral("면서"), QStringLiteral("거나"), QStringLiteral("다가"),
            // English function words / conjunctions / prepositions
            QStringLiteral("a"), QStringLiteral("an"), QStringLiteral("the"), QStringLiteral("to"),
            QStringLiteral("of"), QStringLiteral("for"), QStringLiteral("with"), QStringLiteral("and"),
            QStringLiteral("or"), QStringLiteral("but"), QStringLiteral("because"), QStringLiteral("if"),
            QStringLiteral("when"), QStringLiteral("while"), QStringLiteral("that"), QStringLiteral("which"),
            QStringLiteral("in"), QStringLiteral("on"), QStringLiteral("at"), QStringLiteral("from")
        };
        const QString last = s.section(QRegularExpression(QStringLiteral("\\s+")), -1);
        if (incomplete.contains(last)) return false;
        // Do not prematurely commit an obviously open Korean connective ending.
        static const QRegularExpression openKorean(QStringLiteral("(는데|지만|면서|려고|거나|다가|니까|고|면|서)$"));
        return !openKorean.match(s).hasMatch();
    }

    QString hypothesis_;
    QString committed_;
    qint64 changedAtMs_ = 0;
};
