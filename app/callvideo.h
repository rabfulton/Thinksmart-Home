#pragma once
#include <QQuickPaintedItem>
#include <QImage>
#include <QTimer>
class CallVideo : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QString path READ path WRITE setPath NOTIFY pathChanged)
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
    Q_PROPERTY(bool hasFrame READ hasFrame NOTIFY frameChanged)
public:
    explicit CallVideo(QQuickItem *parent=nullptr);
    QString path()const{return m_path;}
    void setPath(const QString &path);
    bool active()const{return m_timer.isActive();}
    void setActive(bool active);
    bool hasFrame()const{return !m_image.isNull();}
    void paint(QPainter *painter)override;
signals:
    void pathChanged();
    void activeChanged();
    void frameChanged();
private:
    void read();
    QString m_path;
    QTimer m_timer;
    QImage m_image;
    quint32 m_sequence=0;
};
