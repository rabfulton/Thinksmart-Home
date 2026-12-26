#include "cardart.h"
#include "rules.h"
#include <QPainter>
#include <QPainterPath>
namespace {
const QColor gold("#d4993e"), navy("#142d46"), paper("#fffdf5"), red("#c13440");
void glyph(QPainter &p, int x, int y, const QString &str, int size, QColor color, bool bold = false) {
    QFont font("DejaVu Sans");
    font.setPixelSize(size);
    font.setBold(bold);
    font.setLetterSpacing(QFont::AbsoluteSpacing, -2);
    p.setFont(font);
    p.setPen(color);
    p.drawText(QRectF(x - 90, y - 50, 180, 100), Qt::AlignCenter, str);
}
void court(QPainter &p, int r, QColor ink) {
    QColor cloth = ink == navy ? red : navy;
    p.setPen(Qt::NoPen);
    auto shape = [&](QColor fill, QPolygonF polygon) {
        p.setBrush(fill);
        p.drawPolygon(polygon);
    };
    p.setBrush(ink);
    p.drawRoundedRect(QRect(38, 94, 124, 53), 10, 10);
    shape(cloth, {{40, 140}, {40, 109}, {76, 95}, {145, 140}});
    shape(gold, {{43, 140}, {95, 103}, {102, 108}, {61, 140}});
    shape(paper, {{110, 102}, {142, 140}, {128, 140}, {99, 105}});
    p.setBrush(navy);
    p.drawEllipse(QRect(68, 57, 67, 59));
    p.setBrush(QColor("#ffdcac"));
    p.drawRoundedRect(QRect(76, 68, 44, 42), 14, 14);
    p.setBrush(navy);
    p.drawEllipse(QPoint(88, 85), 3, 3);
    p.drawEllipse(QPoint(108, 85), 3, 3);
    p.setPen(QPen(red, 3));
    p.drawLine(94, 99, 104, 99);
    p.setPen(Qt::NoPen);
    if (r == 13)
        shape(navy,
              {{76, 88}, {90, 101}, {97, 106}, {108, 103}, {124, 90}, {114, 119}, {101, 126}, {80, 109}});
    if (r == 11) {
        shape(cloth, {{62, 73}, {79, 52}, {127, 54}, {141, 76}});
        shape(gold, {{58, 71}, {127, 66}, {133, 76}, {61, 77}});
        p.setBrush(red);
        p.drawEllipse(QRect(121, 39, 16, 31));
    } else {
        shape(gold, {{65, 50}, {84, 62}, {99, 43}, {114, 62}, {134, 50}, {126, 75}, {72, 75}});
        p.setBrush(cloth);
        p.drawEllipse(QPoint(99, 64), 5, 6);
        if (r == 12) {
            p.setBrush(gold);
            p.drawEllipse(QPoint(124, 94), 5, 7);
            p.drawEllipse(QPoint(72, 94), 5, 7);
        }
    }
    p.setBrush(gold);
    p.drawEllipse(QPoint(56, 113), 9, 9);
    p.setBrush(paper);
    p.drawEllipse(QPoint(56, 113), 4, 4);
}
void back(QPainter &p, int design) {
    const QColor base = QList<QColor>{"#1e4663", "#8d3044", "#23594d"}.value(design, navy);
    p.setPen(Qt::NoPen);
    p.setBrush(base);
    p.drawRoundedRect(QRect(9, 9, 182, 262), 10, 10);
    p.setPen(QPen(QColor("#60ffdf9b"), 2));
    p.setClipRect(16, 16, 168, 248);
    for (int x = -260; x < 480; x += 24) {
        p.drawLine(x, 12, x + 256, 268);
        p.drawLine(x, 12, x - 256, 268);
    }
    p.setClipping(false);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor("#f4d091"), 3));
    p.drawRoundedRect(QRect(16, 16, 168, 248), 6, 6);
    p.setBrush(base);
    p.drawEllipse(QPoint(100, 140), 63, 63);
    p.drawEllipse(QPoint(100, 140), 53, 53);
    glyph(p, 100, 138, QStringList{"♠", "♥", "♣"}.value(design), 72, QColor("#ffe7b5"));
}
} // namespace
QImage CardArt::requestImage(const QString &id, QSize *size, const QSize &) {
    const auto parts = id.split('/');
    const int c = parts.value(0).toInt(), option = parts.value(1).toInt();
    QImage img(200, 280, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    if (size)
        *size = img.size();
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor("#cec9b9"), 2));
    p.setBrush(paper);
    p.drawRoundedRect(QRect(1, 1, 198, 278), 14, 14);
    if (c < 0) {
        back(p, option);
        return img;
    }
    int s = Cards::suit(c), r = Cards::rank(c);
    if (s > 3)
        return img;
    auto ink = option ? QList<QColor>{"#107552", "#1a62a4", red, navy}[s] : Cards::red(c) ? red : navy;
    auto symbol = QString("♣♦♥♠").mid(s, 1);
    const QString label = r == 10 ? "10" : QString("A23456789TJQK").mid(r - 1, 1);
    for (int side = 0; side < 2; ++side) {
        glyph(p, r == 10 ? 37 : 28, 29, label, 48, ink, true);
        glyph(p, r == 10 ? 90 : 71, 29, symbol, 48, ink);
        if (r >= 11)
            court(p, r, ink);
        p.translate(200, 280);
        p.rotate(180);
    }
    if (r == 1)
        glyph(p, 100, 140, symbol, 124, ink);
    else if (r <= 10) {
        int rows = r <= 3 ? 1 : r <= 5 ? 2 : r <= 8 ? 3 : 4;
        for (int i = 0; i < rows; ++i) {
            int y = rows == 1 ? 85 : 76 + 128 * i / (rows - 1);
            if (rows == 1) {
                glyph(p, 100, y, symbol, 56, ink);
                glyph(p, 100, 280 - y, symbol, 56, ink);
            } else
                for (int x : {54, 146})
                    glyph(p, x, y, symbol, rows == 4 ? 42 : 48, ink);
        }
        if (r == 3 || r == 5 || r == 9)
            glyph(p, 100, 140, symbol, 48, ink);
        if (r == 7 || r == 8 || r == 10)
            glyph(p, 100, r == 10 ? 98 : 108, symbol, 42, ink);
        if (r == 8 || r == 10)
            glyph(p, 100, r == 10 ? 182 : 172, symbol, 42, ink);
    }
    return img;
}
