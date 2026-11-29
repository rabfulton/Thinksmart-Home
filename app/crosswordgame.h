#pragma once
#include <QObject>
#include <QJsonArray>
#include <QJsonObject>
#include <QVariantList>
#include <QVariantMap>

class CrosswordGame : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool coded READ coded CONSTANT)
    Q_PROPERTY(bool ready READ ready NOTIFY changed)
    Q_PROPERTY(bool finished READ finished NOTIFY changed)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY changed)
    Q_PROPERTY(int columns READ columns NOTIFY changed)
    Q_PROPERTY(int rowCount READ rowCount NOTIFY changed)
    Q_PROPERTY(int selectedCode READ selectedCode NOTIFY changed)
    Q_PROPERTY(QVariantList cells READ cells NOTIFY changed)
    Q_PROPERTY(QVariantMap keyboard READ keyboard NOTIFY changed)
    Q_PROPERTY(QString letters READ letters NOTIFY changed)
    Q_PROPERTY(QString draft READ draft NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(QString message READ message NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
public:
    explicit CrosswordGame(bool coded,QObject *parent=nullptr);
    void setActive(bool value);
    bool coded()const{return m_coded;}
    bool ready()const{return m_ready;}
    bool finished()const;
    bool canUndo()const{return m_coded&&!m_undo.isEmpty();}
    int columns()const{return m_puzzle.value("columns").toInt(1);}
    int rowCount()const{return m_puzzle.value("rows").toInt(1);}
    int selectedCode()const{return m_selected;}
    QVariantList cells()const;
    QVariantMap keyboard()const;
    QString letters()const{return m_letters.toUpper();}
    QString draft()const{return m_draft.toUpper();}
    QString status()const;
    QString message()const;
    QString error()const{return m_error;}
    Q_INVOKABLE void newGame();
    Q_INVOKABLE void selectCell(int index);
    Q_INVOKABLE void typeLetter(const QString &letter);
    Q_INVOKABLE void backspace();
    Q_INVOKABLE void submit();
    Q_INVOKABLE void hint();
    Q_INVOKABLE void undo();
    Q_INVOKABLE void shuffle();
signals:
    void changed();
private:
    bool m_coded,m_active=false,m_ready=false,m_loaded=false,m_invalid=false;
    int m_selected=0;
    QJsonArray m_pack;
    QJsonObject m_puzzle;
    QString m_letters,m_draft,m_alphabet,m_assigned,m_given,m_notice,m_error;
    QStringList m_found,m_bonus,m_recent,m_undo;
    QString gameId()const{return m_coded?"codeword":"letterlinks";}
    bool allowed()const;
    QString grid()const{return m_puzzle.value("grid").toString();}
    QJsonArray wordSlots()const{return m_puzzle.value("words").toArray();}
    void choose(const QJsonObject &puzzle);
    void checkpoint();
    void load();
    void save();
    bool validAssignment(const QString &text)const;
};
