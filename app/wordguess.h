#pragma once
#include <QObject>
#include <QJsonObject>
#include <QVariantList>
#include <QVariantMap>

class WordGuess : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool ready READ ready NOTIFY changed)
    Q_PROPERTY(bool canHint READ canHint NOTIFY changed)
    Q_PROPERTY(bool finished READ finished NOTIFY changed)
    Q_PROPERTY(bool won READ won NOTIFY changed)
    Q_PROPERTY(QString draft READ draft NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(QString message READ message NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(QVariantList rows READ rows NOTIFY changed)
    Q_PROPERTY(QVariantMap keyboard READ keyboard NOTIFY changed)
    Q_PROPERTY(int guessCount READ guessCount NOTIFY changed)
public:
    explicit WordGuess(QObject *parent=nullptr);
    void setActive(bool active);
    bool ready()const{return m_ready;}
    bool canHint()const;
    bool won()const;
    bool finished()const;
    QString draft()const{return m_round.draft;}
    QString status()const;
    QString message()const;
    QString error()const{return m_error;}
    QVariantList rows()const;
    QVariantMap keyboard()const;
    int guessCount()const{return m_round.guesses.size();}
    Q_INVOKABLE void typeLetter(const QString &letter);
    Q_INVOKABLE void backspace();
    Q_INVOKABLE void submit();
    Q_INVOKABLE void newGame();
    Q_INVOKABLE void hint();
    static QList<int> evaluate(const QString &guess,const QString &answer);
    static QString path();
signals:
    void changed();
private:
    struct Round {QString answer,draft,hintLetters;QStringList guesses;QList<int> hintPositions;};
    Round m_round;
    QJsonObject m_saved;
    QStringList m_recent;
    QString m_notice,m_error;
    bool m_active=false,m_ready=false,m_loaded=false,m_invalid=false;
    bool allowed()const;
    Round freshRound();
    QList<int> positionalHints()const;
    QString letterHints()const;
    QString hintText()const;
    void load();
    void save();
    static bool letters(const QString &word,int min,int max);
    static QJsonObject encode(const Round &round);
    bool decode(const QJsonObject &json,Round &round)const;
};
