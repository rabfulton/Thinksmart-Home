#pragma once
#include <QQuickImageProvider>
class CardArt final : public QQuickImageProvider {
public:
    CardArt() : QQuickImageProvider(Image) {}
    QImage requestImage(const QString &id, QSize *size, const QSize &) override;
};
