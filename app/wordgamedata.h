#pragma once
#include <QJsonArray>
#include <QJsonObject>

// Immutable, lazily loaded host-generated puzzle packs shared by both crosswords.
namespace WordGameData {
QJsonArray pack(const QString &game, QString &error);
QString licence();
QString savePath(const QString &game);
bool write(const QString &game, const QJsonObject &state, QString &error);
bool archive(const QString &game, QString &error);
}
