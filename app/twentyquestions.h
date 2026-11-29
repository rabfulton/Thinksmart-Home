#pragma once
#include <QObject>
#include <QJsonObject>
#include <QMap>
#include <QStringList>
#include <QVariantList>

class TwentyQuestions : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool ready READ ready NOTIFY changed)
    Q_PROPERTY(bool answered READ answered NOTIFY changed)
    Q_PROPERTY(bool finished READ finished NOTIFY changed)
    Q_PROPERTY(bool reviewing READ reviewing NOTIFY changed)
    Q_PROPERTY(int number READ number NOTIFY changed)
    Q_PROPERTY(int score READ score NOTIFY changed)
    Q_PROPERTY(int best READ best NOTIFY changed)
    Q_PROPERTY(int rounds READ rounds NOTIFY changed)
    Q_PROPERTY(int accuracy READ accuracy NOTIFY changed)
    Q_PROPERTY(int attempts READ attempts NOTIFY changed)
    Q_PROPERTY(int reviewCount READ reviewCount NOTIFY changed)
    Q_PROPERTY(int secureCount READ secureCount NOTIFY changed)
    Q_PROPERTY(QString prompt READ prompt NOTIFY changed)
    Q_PROPERTY(QString category READ category NOTIFY changed)
    Q_PROPERTY(QString kind READ kind NOTIFY changed)
    Q_PROPERTY(QString feedback READ feedback NOTIFY changed)
    Q_PROPERTY(QString explanation READ explanation NOTIFY changed)
    Q_PROPERTY(QString source READ source NOTIFY changed)
    Q_PROPERTY(QVariantList sequence READ sequence NOTIFY changed)
    Q_PROPERTY(QVariantMap answerSymbol READ answerSymbol NOTIFY changed)
    Q_PROPERTY(QString chosenAnswer READ chosenAnswer NOTIFY changed)
    Q_PROPERTY(QVariantMap reference READ reference NOTIFY changed)
    Q_PROPERTY(QString sourceNotes READ sourceNotes CONSTANT)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(QVariantList options READ options NOTIFY changed)
    Q_PROPERTY(QVariantList statistics READ statistics NOTIFY changed)
public:
    explicit TwentyQuestions(QObject *parent=nullptr):QObject(parent){}
    void setActive(bool active);
    bool ready()const{return !m_invalid&&m_cards.size()==20;}
    bool answered()const{return ready()&&!finished()&&m_cards[m_index].answer>=0;}
    bool finished()const{return ready()&&m_index==20;}
    bool reviewing()const{return m_reviewing;}
    int number()const{return qMin(m_index+1,20);}
    int score()const;
    int best()const{return m_reviewing?m_reviewBest:m_best;}
    int rounds()const{return m_rounds;}
    int accuracy()const;
    int attempts()const;
    int reviewCount()const;
    int secureCount()const;
    QString prompt()const;
    QString category()const;
    QString kind()const;
    QString feedback()const;
    QString explanation()const;
    QString source()const;
    QVariantMap reference()const;
    QString sourceNotes()const;
    QString error()const{return m_error;}
    QVariantList options()const;
    QVariantList sequence()const;
    QVariantMap answerSymbol()const;
    QString chosenAnswer()const;
    QVariantList statistics()const;
    Q_INVOKABLE void answer(int index);
    Q_INVOKABLE void next();
    Q_INVOKABLE void newRound(bool review=false);
signals:
    void changed();
private:
    friend class TwentyQuestionsTests;
    struct Card {QString id;QStringList options;int answer=-1;};
    struct Progress {int seen=0,correct=0,streak=0;QString lastDay;bool review=false;};
    bool m_active=false,m_loaded=false,m_invalid=false,m_reviewing=false;
    int m_index=0,m_best=0,m_reviewBest=0,m_rounds=0;
    QList<Card> m_cards;
    QMap<QString,QJsonObject> m_bank;
    QMap<QString,Progress> m_progress;
    QStringList m_recent;
    QString m_error;
    bool allowed()const;
    bool loadBank();
    const QJsonObject question()const;
    void load();
    bool replaceRetired();
    void save();
};
