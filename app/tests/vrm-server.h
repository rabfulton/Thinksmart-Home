#pragma once
#include <QTcpServer>
#include <QUdpSocket>
#include <QSslSocket>
#include <QSslCertificate>
#include <QSslKey>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QNetworkDatagram>
#include <QTimer>
#include <QtEndian>

// Local DNS plus TLS endpoint: no public DNS, API account or ignored SSL errors.
class VrmServer : public QTcpServer {
public:
    QUdpSocket dns;
    QSslCertificate certificate;
    QSslKey key;
    QList<QHostAddress> answers{QHostAddress("127.0.0.2"),QHostAddress::LocalHost};
    QList<QHostAddress> ipv6Answers;
    QList<QByteArray> targets,hosts,authorizations;
    QList<quint16> questions;
    int stallCount=1,status=200;
    bool dnsBlackhole=false,dnsMissing=false,oversize=false,trickleStalls=false;
    qint64 measurement=0;
    explicit VrmServer(const QString &folder,QHostAddress bindAddress=QHostAddress::LocalHost) {
        QFile cert(folder+"/cert.pem"),privateKey(folder+"/key.pem");
        cert.open(QIODevice::ReadOnly);privateKey.open(QIODevice::ReadOnly);
        certificate=QSslCertificate(cert.readAll());key=QSslKey(privateKey.readAll(),QSsl::Rsa);
        listen(bindAddress);
        dns.bind(QHostAddress::LocalHost,0);
        connect(&dns,&QUdpSocket::readyRead,this,[this](){while(dns.hasPendingDatagrams()) {
            const auto datagram=dns.receiveDatagram();const auto query=datagram.data();
            int end=12;
            while(end<query.size()&&quint8(query[end]))end+=1+quint8(query[end]);
            if(end+5>query.size())continue;
            const auto type=qFromBigEndian<quint16>(reinterpret_cast<const uchar*>(query.constData()+end+1));
            questions.append(type);if(dnsBlackhole)continue;
            QByteArray response=query.left(2);
            auto u16=[&](quint16 value){response.append(char(value>>8));response.append(char(value));};
            const auto records=type==1?answers:type==28?ipv6Answers:QList<QHostAddress>();
            u16(dnsMissing?0x8183:0x8180);u16(1);u16(dnsMissing?0:records.size());u16(0);u16(0);
            response+=query.mid(12,end+5-12);
            if(!dnsMissing)for(const auto &address:records) {
                u16(0xc00c);u16(type);u16(1);u16(0);u16(60);u16(type==1?4:16);
                if(type==1){const auto value=address.toIPv4Address();u16(value>>16);u16(value);}
                else{const auto value=address.toIPv6Address();response.append(reinterpret_cast<const char*>(value.c),16);}
            }
            dns.writeDatagram(response,datagram.senderAddress(),datagram.senderPort());
        }});
    }
    QString url()const{return "https://localhost:"+QString::number(serverPort())+"/v2";}
protected:
    void incomingConnection(qintptr descriptor) override {
        auto socket=new QSslSocket(this);
        socket->setSocketDescriptor(descriptor);socket->setLocalCertificate(certificate);socket->setPrivateKey(key);
        socket->setPeerVerifyMode(QSslSocket::VerifyNone); // Server requests no client certificate.
        connect(socket,&QSslSocket::disconnected,socket,&QObject::deleteLater);
        connect(socket,&QSslSocket::readyRead,this,[this,socket](){
            const auto data=socket->property("buffer").toByteArray()+socket->readAll();socket->setProperty("buffer",data);
            if(socket->property("handled").toBool()||!data.contains("\r\n\r\n"))return;
            socket->setProperty("handled",true);
            const auto target=data.split('\n').first().split(' ').value(1);targets.append(target);
            QByteArray host,authorization;
            for(const auto &line:data.split('\n')) {
                if(line.toLower().startsWith("host:"))host=line.mid(5).trimmed();
                if(line.toLower().startsWith("x-authorization:"))authorization=line.mid(16).trimmed();
            }
            hosts.append(host);authorizations.append(authorization);
            if(targets.size()<=stallCount) {
                if(trickleStalls) {
                    socket->write("HTTP/1.1 200 OK\r\nContent-Length: 100000\r\n\r\n");
                    auto timer=new QTimer(socket);
                    connect(timer,&QTimer::timeout,socket,[socket](){socket->write(" ");});timer->start(20);
                }
                return;
            }
            QJsonObject body{{"success",true}};
            if(target=="/v2/users/me")body.insert("user",QJsonObject{{"id",9}});
            else if(target=="/v2/users/9/installations")body.insert("records",QJsonArray{QJsonObject{{"idSite",7},{"name","Fixture"}}});
            else body.insert("records",QJsonArray{QJsonObject{{"code","bs"},{"rawValue",72.5},{"timestamp",measurement}}});
            const auto bytes=oversize?QByteArray(2*1024*1024+1,'x'):QJsonDocument(body).toJson(QJsonDocument::Compact);
            const auto response="HTTP/1.1 "+QByteArray::number(status)+" Status\r\nConnection: close\r\nContent-Type: application/json\r\nRetry-After: 120\r\nContent-Length: "+QByteArray::number(bytes.size())+"\r\n\r\n"+bytes;
            socket->write(response);socket->disconnectFromHost();
        });
        socket->startServerEncryption();
    }
};
