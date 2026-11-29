#include "englishwords.h"
#include <QFile>
#include <QByteArrayView>
#include <QResource>
#include <QJsonDocument>
#include <QJsonObject>
#include <QCryptographicHash>
#include <algorithm>

EnglishWords &EnglishWords::instance(){static EnglishWords words;return words;}
bool EnglishWords::load(QString &error){
    if(m_ready)return true;
    Q_INIT_RESOURCE(english_words);
    auto read=[](const QString &name){QFile file(":/wordlists/"+name);return file.open(QIODevice::ReadOnly)?file.readAll():QByteArray();};
    const auto manifest=QJsonDocument::fromJson(read("manifest.json")).object();const auto hashes=manifest.value("files").toObject();
    auto verified=[&](const QString &name){auto bytes=read(name);if(bytes.isEmpty()||QString::fromLatin1(QCryptographicHash::hash(bytes,QCryptographicHash::Sha256).toHex())!=hashes.value(name).toString())return QByteArray();return bytes;};
    auto words=verified("english-gb.txt"),answers=verified("wordguess-v1.txt");
    if(manifest.value("answerVersion")!="wordguess-v1"||words.isEmpty()||answers.isEmpty()){error="The bundled word lists are missing or damaged.";return false;}
    m_bytes=words;m_offsets.clear();
    for(int i=0;i<m_bytes.size();++i)if(i==0||m_bytes[i-1]=='\n')m_offsets.append(i);
    m_answers=QString::fromLatin1(answers).split('\n',Qt::SkipEmptyParts);
    if(m_offsets.size()!=manifest.value("wordCount").toInt()||m_answers.size()!=manifest.value("answerCount").toInt()||m_answers.size()<1500){error="The bundled word lists are incomplete.";m_bytes.clear();m_offsets.clear();m_answers.clear();return false;}
    m_ready=true;return true;
}
bool EnglishWords::contains(const QString &word)const{
    if(!m_ready||word.size()<2||word.size()>15)return false;
    const auto needle=word.toLatin1();
    auto line=[&](quint32 offset){auto end=m_bytes.indexOf('\n',offset);return QByteArrayView(m_bytes.constData()+offset,(end<0?m_bytes.size():end)-offset);};
    const auto found=std::lower_bound(m_offsets.begin(),m_offsets.end(),needle,[&](quint32 offset,const QByteArray &value){return line(offset).compare(value)<0;});
    return found!=m_offsets.end()&&line(*found)==QByteArrayView(needle);
}
QString EnglishWords::licence()const{QFile file(":/wordlists/LICENSE");return file.open(QIODevice::ReadOnly)?QString::fromUtf8(file.readAll()):QString();}
bool EnglishWords::hasPrefix(const QString &prefix)const{
    if(!m_ready||prefix.isEmpty()||prefix.size()>15)return false;
    const auto needle=prefix.toLatin1();
    auto line=[&](quint32 offset){auto end=m_bytes.indexOf('\n',offset);return QByteArrayView(m_bytes.constData()+offset,(end<0?m_bytes.size():end)-offset);};
    const auto found=std::lower_bound(m_offsets.begin(),m_offsets.end(),needle,[&](quint32 offset,const QByteArray &value){return line(offset).compare(value)<0;});
    return found!=m_offsets.end()&&line(*found).startsWith(QByteArrayView(needle));
}
QString EnglishWords::matchingWord(const QString &pattern)const{
    if(!m_ready||pattern.size()<3||pattern.size()>15)return {};
    for(QChar c:pattern)if(c!='*'&&(c<'a'||c>'z'))return {};
    const int wildcard=pattern.indexOf('*');
    if(wildcard<0)return contains(pattern)?pattern:QString();
    const auto needle=pattern.toLatin1(),prefix=needle.left(wildcard);
    auto line=[&](quint32 offset){auto end=m_bytes.indexOf('\n',offset);return QByteArrayView(m_bytes.constData()+offset,(end<0?m_bytes.size():end)-offset);};
    auto found=std::lower_bound(m_offsets.begin(),m_offsets.end(),prefix,[&](quint32 offset,const QByteArray &value){return line(offset).compare(value)<0;});
    // Scan the matching prefix range once, rather than expanding 26^wildcards.
    for(;found!=m_offsets.end();++found){
        const auto candidate=line(*found);if(!candidate.startsWith(QByteArrayView(prefix)))break;
        if(candidate.size()!=needle.size())continue;
        bool matches=true;for(int i=0;i<needle.size();++i)if(needle[i]!='*'&&needle[i]!=candidate[i]){matches=false;break;}
        if(matches)return QString::fromLatin1(candidate.data(),candidate.size());
    }
    return {};
}
