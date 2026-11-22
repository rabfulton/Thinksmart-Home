#include "callvideo.h"
#include "callframe.h"
#include <QFile>
#include <QPainter>
#include <QtEndian>
#include <sys/file.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
CallVideo::CallVideo(QQuickItem *parent):QQuickPaintedItem(parent){m_timer.setInterval(66);connect(&m_timer,&QTimer::timeout,this,&CallVideo::read);setAntialiasing(false);}
void CallVideo::setPath(const QString &path){if(m_path==path)return;m_path=path;m_sequence=0;m_image={};update();emit pathChanged();emit frameChanged();}
void CallVideo::setActive(bool value){if(value==active())return;if(value)m_timer.start();else{m_timer.stop();m_image={};m_sequence=0;update();emit frameChanged();}emit activeChanged();}
void CallVideo::read(){
    auto clear=[this](){if(!m_image.isNull()){m_image={};m_sequence=0;update();emit frameChanged();}};
    int fd=::open(QFile::encodeName(m_path),O_RDONLY|O_CLOEXEC|O_NOFOLLOW);if(fd<0){clear();return;}
    if(flock(fd,LOCK_SH|LOCK_NB)){::close(fd);return;}
    quint32 header[5]={};struct stat info{};
    bool ok=!fstat(fd,&info)&&S_ISREG(info.st_mode)&&pread(fd,header,sizeof(header),0)==sizeof(header);
    for(auto &v:header)v=qFromLittleEndian(v);
    const auto w=header[1],h=header[2],stride=header[3];
    ok=ok&&header[0]==TS_CALL_FRAME_MAGIC&&w>0&&w<=TS_CALL_FRAME_MAX_WIDTH&&h>0&&h<=TS_CALL_FRAME_MAX_HEIGHT&&stride==w*4&&info.st_size==qint64(sizeof(header)+stride*h);
    if(!ok)clear();
    if(ok&&header[4]!=m_sequence){
        QImage image(w,h,QImage::Format_RGB32);
        ok=pread(fd,image.bits(),stride*h,sizeof(header))==ssize_t(stride*h);
        if(ok){
            // libre's VID_FMT_RGB32 is B,G,R,X with X=0, not an alpha channel.
            // Qt's RGB32 paint paths require 0xffRRGGBB; copying X=0 through
            // the painted-item texture makes a valid picture transparent.
            auto *pixels=reinterpret_cast<QRgb*>(image.bits());
            for(quint32 i=0;i<w*h;++i)pixels[i]|=0xff000000u;
            bool first=m_image.isNull();m_image=image;m_sequence=header[4];update();if(first)emit frameChanged();
        }
    }
    flock(fd,LOCK_UN);::close(fd);
}
void CallVideo::paint(QPainter *painter){if(m_image.isNull())return;QSizeF size=m_image.size();size.scale(boundingRect().size(),Qt::KeepAspectRatio);QRectF target(QPointF((width()-size.width())/2,(height()-size.height())/2),size);painter->drawImage(target,m_image);}
