#pragma once
#include <QByteArray>
#include <QStringList>
#include <QVector>

// Shared immutable vocabulary for word games. Loaded only when requested by an
// enabled game; the full list uses one byte buffer and compact line offsets.
class EnglishWords {
public:
    static EnglishWords &instance();
    bool load(QString &error);
    bool ready() const { return m_ready; }
    bool contains(const QString &word) const;
    bool hasPrefix(const QString &prefix) const;
    QString matchingWord(const QString &pattern) const; // '*' matches one letter.
    const QStringList &answers() const { return m_answers; }
    bool isAnswer(const QString &word) const { return m_answers.contains(word); }
    int wordCount() const { return m_offsets.size(); }
    QString licence() const;
private:
    bool m_ready=false;
    QByteArray m_bytes;
    QVector<quint32> m_offsets;
    QStringList m_answers;
};
