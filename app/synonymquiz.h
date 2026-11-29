#pragma once
#include <QObject>
#include <QJsonArray>
#include <QJsonObject>
#include <QStringList>
#include <QVariantList>

class SynonymQuiz : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool ready READ ready NOTIFY changed)
    Q_PROPERTY(bool answered READ answered NOTIFY changed)
    Q_PROPERTY(QString word READ word NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(QString explanation READ explanation NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(QVariantList options READ options NOTIFY changed)
public:
    explicit SynonymQuiz(QObject *parent=nullptr):QObject(parent){}
    void setActive(bool active);
    bool ready()const{return !m_question.isEmpty()&&!m_invalid;}
    bool answered()const{return m_selected>=0;}
    QString word()const{return m_question.value("word").toString();}
    QString status()const;
    QString explanation()const;
    QString error()const{return m_error;}
    QVariantList options()const;
    Q_INVOKABLE void answer(int index);
    Q_INVOKABLE void next();
signals:
    void changed();
private:
    bool m_active=false,m_loaded=false,m_invalid=false;
    int m_selected=-1,m_correct=0,m_total=0;
    QString m_error;
    QJsonArray m_pack;
    QJsonObject m_question;
    QStringList m_options,m_recent;
    bool allowed()const;
    void load();
    void save();
};
