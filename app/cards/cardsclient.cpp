#include "cardsclient.h"
#include "../deviceconfig.h"
#include <QFutureWatcher>
#include <QPromise>
#include <QThreadPool>
#include <QRandomGenerator>
#include <QSettings>
#include <memory>

namespace {
QVariantList list(const Cards::Hand &h) {
    QVariantList out;
    for (int c : h)
        out.append(c);
    return out;
}
QVariantMap ginHand(const Cards::GinLayout &layout) {
    QVariantList cards, groups;
    auto append = [&](const Cards::Hand &hand, int group) {
        for (int c : hand) {
            cards.append(c);
            groups.append(group);
        }
    };
    int sets = 0;
    for (int i = 0; i < layout.melds.size(); ++i) {
        const auto &meld = layout.melds[i];
        if (Cards::rank(meld.first()) == Cards::rank(meld.last()))
            ++sets;
        append(meld, i + 1);
    }
    append(layout.laidOff, -1);
    append(layout.loose, 0);
    return {{"cards", cards}, {"groups", groups}, {"deadwood", layout.deadwood},
            {"sets", sets}, {"runs", layout.melds.size() - sets}, {"laidOff", layout.laidOff.size()}};
}
constexpr int maxMoves = 8192;
const QMap<QString, int> limits{{"felt", 2}, {"back", 2}, {"four", 1}, {"awake", 1},
                                {"blackjackAutoDeal", 1}, {"cribTrainer", 1}};
} // namespace
CardsClient::CardsClient() {
    timer.setSingleShot(true);
    timer.setInterval(350);
    connect(&timer, &QTimer::timeout, this, &CardsClient::save);
}
CardsClient::~CardsClient() { save(); }
bool CardsClient::usable() const { return m_active && DeviceConfig::enabled("cards"); }
void CardsClient::setActive(bool value) {
    value = value && DeviceConfig::enabled("cards");
    if (value == m_active)
        return;
    if (value) {
        QSettings settings;
        for (auto it = limits.begin(); it != limits.end(); ++it) {
            const int fallback = it.key() == "cribTrainer" ? 1 : 0;
            m_prefs[it.key()] = qBound(0, settings.value("cards/" + it.key(), fallback).toInt(), it.value());
        }
    } else
        save();
    cancelAdvice();
    m_active = value;
    emit changed();
}
void CardsClient::preference(const QString &key, int value) {
    if (!usable() || value < 0 || value > limits.value(key, -1))
        return;
    m_prefs[key] = value;
    QSettings().setValue("cards/" + key, value);
    emit changed();
}
QString CardsClient::path(const QString &id) const {
    return qEnvironmentVariable("THINKSMART_CARDS_DIR",
                                QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) +
                                    "/cards") +
           "/" + id + ".json";
}
void CardsClient::dirty() {
    // A completed game is immutable. An initial blackjack can settle on the deal.
    if (game.finished()) {
        ++played;
        if (game.won()) {
            ++wins;
            ++streak;
        } else
            streak = 0;
    }
    scheduleSave();
}
void CardsClient::scheduleSave() {
    m_dirty = true;
    timer.start();
    emit changed();
}
void CardsClient::save() {
    timer.stop();
    if (!m_dirty || game.id.isEmpty())
        return;
    QJsonArray history;
    for (const auto &m : moves)
        history.append(QJsonArray::fromVariantList(list(m)));
    QJsonObject data{{"version", 1},     {"game", game.id},  {"seed", game.seed}, {"variant", game.variant},
                     {"moves", history}, {"played", played}, {"wins", wins},      {"streak", streak}};
    if (game.id == "hearts" && game.variant == 1) {
        // Old versions cannot reproduce Standard opponents' new choices.
        data["version"] = 2;
        data["legacyMoves"] = legacyHeartsMoves;
    }
    if (game.id == "blackjack")
        data["training"] = training.save();
    auto bytes = QJsonDocument(data).toJson(QJsonDocument::Compact);
    QSaveFile file(path(game.id));
    if (!QDir().mkpath(QFileInfo(file.fileName()).absolutePath()) || !file.open(QIODevice::WriteOnly) ||
        !file.setPermissions(QFile::ReadOwner | QFile::WriteOwner) || file.write(bytes) != bytes.size() ||
        !file.commit()) {
        m_problem = "Cannot save this game. Check storage and try again.";
        emit changed();
        return;
    }
    m_dirty = false;
    if (!m_problem.isEmpty()) {
        m_problem.clear();
        emit changed();
    }
}
// Replay only validated moves. Saves cannot inject arbitrary piles, scores or bot turns.
bool CardsClient::restore(const QByteArray &data, const QString &id) {
    auto o = QJsonDocument::fromJson(data).object();
    Cards::Game restored;
    const int version = o["version"].toInt();
    if ((version != 1 && !(version == 2 && id == "hearts" && o["variant"].toInt() == 1)) ||
        o["game"] != id || !o["moves"].isArray() ||
        o["moves"].toArray().size() > maxMoves || !restored.start(id, o["seed"].toInt(), o["variant"].toInt()))
        return false;
    played = o["played"].toInt(-1);
    wins = o["wins"].toInt(-1);
    streak = o["streak"].toInt(-1);
    if (streak < 0 || wins < streak || played < wins || played > 100000000)
        return false;
    // Saves contain automatic-turn markers, not the cards the opponents chose.
    // Replay exactly the old prefix, then use current strategy even mid-hand.
    const int count = o["moves"].toArray().size();
    const int legacy = version == 2 ? o["legacyMoves"].toInt(-1) : (id == "hearts" ? count : 0);
    if (legacy < 0 || legacy > count)
        return false;
    QList<Cards::Move> history;
    for (auto entry : o["moves"].toArray()) {
        Cards::Move m;
        if (!entry.isArray() || entry.toArray().size() > 3)
            return false;
        for (auto v : entry.toArray()) {
            int n = v.toInt(-3);
            if (n < -2 || n > 103)
                return false;
            m.append(n);
        }
        restored.match.legacyHearts = history.size() < legacy;
        if (!restored.play(m))
            return false;
        history.append(m);
    }
    if (id == "blackjack" && o.contains("training") &&
        (!training.restore(o["training"].toObject()) || (training.assisted && restored.finished())))
        return false;
    restored.match.legacyHearts = false;
    legacyHeartsMoves = legacy;
    game = restored;
    moves = history;
    return true;
}
void CardsClient::open(const QString &id) {
    if (!usable() || !game.id.isEmpty() || !Cards::ids.contains(id))
        return;
    m_problem.clear();
    played = wins = streak = 0;
    training = {};
    QFile file(path(id));
    if (file.exists()) {
        if (!file.open(QIODevice::ReadOnly) || file.size() > 160000 || !restore(file.readAll(), id))
            m_problem = "Unreadable save for " + id + ". The file has been preserved.";
        emit changed();
    } else {
        game.id = id;
        start(0, 1);
    }
}
void CardsClient::menu() {
    if (!usable())
        return;
    save();
    if (m_dirty)
        return;
    cancelAdvice();
    game = {};
    moves.clear();
    undone.clear();
    m_problem.clear();
    emit changed();
}
void CardsClient::start(int seed, int variant) {
    if (!usable() || game.id.isEmpty())
        return;
    auto id = game.id;
    if (!seed)
        seed = QRandomGenerator::global()->bounded(1, 1000000);
    if (!game.start(id, seed, variant))
        return;
    cancelAdvice();
    legacyHeartsMoves = 0;
    training.assisted = training.lastAssisted = false;
    moves.clear();
    undone.clear();
    dirty();
}
bool CardsClient::act(const QVariantList &input) {
    if (!usable() || input.isEmpty() || input.size() > 3 || game.id.isEmpty())
        return false;
    if (moves.size() >= maxMoves) {
        m_problem = "Move limit reached. Undo a move or start a new deal.";
        emit changed();
        return false;
    }
    Cards::Move m;
    for (auto v : input) {
        bool ok = false;
        int c = v.toInt(&ok);
        if (!ok || c < -2 || c > 103)
            return false;
        m.append(c);
    }
    if (game.id == "blackjack") {
        if (grading || game.finished() || m.size() != 1 || m.first() < 0 || m.first() > 2 ||
            (m.first() == 2 && !moves.isEmpty()))
            return false;
        evaluate(game, moves.size(), m.first());
        return true;
    }
    if (!game.play(m))
        return false;
    moves.append(m);
    undone.clear();
    dirty();
    return true;
}
void CardsClient::cancelAdvice() {
    ++adviceRequest;
    grading = false;
}
void CardsClient::requestAdvice(int decision) {
    if (!usable() || grading || game.id != "blackjack" || decision < 0 ||
        decision >= moves.size() + (game.finished() ? 0 : 1))
        return;
    evaluate(game, decision, -1);
}
void CardsClient::retryMistake() {
    Cards::Game sample;
    if (usable() && !grading && game.id == "blackjack" && training.replay(sample))
        evaluate(sample, training.missDecision, -1, true);
}
void CardsClient::evaluate(const Cards::Game &source, int decision, int action, bool retry) {
    // Grade the visible position before playing. A review likewise omits all later draws.
    const auto visible = source.match.hands[0].mid(0, 2 + decision);
    const int up = source.match.hands[1].first();
    const bool hint = !retry && action < 0 && decision == moves.size();
    const int choice = retry || decision == moves.size() ? action : moves[decision].first();
    const auto request = ++adviceRequest;
    auto *watcher = new QFutureWatcher<Cards::BlackjackAdvice>(this);
    auto promise = std::make_shared<QPromise<Cards::BlackjackAdvice>>();
    promise->start();
    connect(watcher, &QFutureWatcher<Cards::BlackjackAdvice>::finished, this,
            [this, watcher, request, visible, up, choice, action, hint, decision] {
        watcher->deleteLater();
        if (request != adviceRequest || !usable() || game.id != "blackjack")
            return;
        const auto advice = watcher->result();
        QVariantList scores{advice.values[0], advice.values[1]};
        if (visible.size() == 2)
            scores.append(advice.values[2]);
        const QVariantMap row{{"hand", list(visible)}, {"up", up}, {"total", Cards::blackjack(visible)},
                              {"scores", scores}, {"best", advice.best}, {"choice", choice}, {"bust", advice.bust}};
        if (action < 0) {
            if (hint && !training.assisted) {
                training.assisted = true;
                scheduleSave();
            }
            emit adviceReady(row);
            return;
        }
        grading = false;
        if (!game.play({action})) {
            emit changed();
            return;
        }
        moves.append(Cards::Move{action});
        const bool right = advice.values[advice.best] - advice.values[action] <= 1e-9;
        training.record(right, game.seed, decision);
        dirty();
        if (!right && request == adviceRequest)
            emit correctionReady(row);
    });
    watcher->setFuture(promise->future());
    QThreadPool::globalInstance()->start([promise, visible, up] {
        promise->addResult(Cards::adviseBlackjack(visible, up));
        promise->finish();
    });
    if (action >= 0) {
        grading = true;
        emit changed();
    }
}
void CardsClient::undo() {
    if (!usable() || !game.patience() || game.finished() || moves.isEmpty())
        return;
    undone.append(moves.takeLast());
    game.solo.deal(game.id, game.seed, game.variant);
    for (const auto &m : moves)
        game.solo.apply(m);
    dirty();
}
void CardsClient::redo() {
    if (!usable() || !game.patience() || undone.isEmpty())
        return;
    auto m = undone.takeLast();
    if (game.play(m)) {
        moves.append(m);
        dirty();
    }
}
QVariantList CardsClient::targets(int from, int at) const {
    QVariantList result;
    if (usable() && game.patience() && !game.finished())
        for (int i = 0; i < 16; ++i)
            if (game.solo.legal(from, at, i))
                result.append(i);
    return result;
}
QVariantList CardsClient::hint() const {
    return usable() && game.patience() ? list(game.solo.hint()) : QVariantList{};
}
QVariantMap CardsClient::cribHint() const {
    if (!usable() || game.id != "cribbage" || !m_prefs.value("cribTrainer").toBool())
        return {};
    const auto &g = game.match;
    if (g.phase == "discard") {
        QVariantList choices;
        for (const auto &d : Cards::cribDiscards(g.hands[0], g.dealer == 0)) {
            auto keep = g.hands[0];
            for (int c : d.cards)
                keep.removeOne(c);
            QList<Cards::CribScore> rows;
            Cards::countHand(keep, -1, false, &rows);
            QVariantMap points;
            for (const auto &row : rows)
                points[row.kind] = points.value(row.kind).toInt() + row.points;
            choices.append(QVariantMap{{"cards", list(d.cards)}, {"average", d.handTotal / 46.0},
                                       {"cribPoints", d.cribPoints}, {"keptPoints", points}});
        }
        return {{"choices", choices}, {"cards", choices.first().toMap()["cards"]}};
    }
    if (g.phase != "peg" || g.turn != 0)
        return {};
    const auto legal = g.legalCrib(0);
    if (legal.isEmpty())
        return {{"reason", "Tap Go. You have no card that fits without going over 31."}};
    int count = 0;
    for (int c : g.table)
        count += Cards::pip(c);
    // Take points first. On ties avoid an easy 15 or 31 and save small cards.
    const bool reply = g.go < 0 && !g.hands[1].isEmpty();
    auto value = [&](int c) {
        const int next = count + Cards::pip(c);
        int risk = 0;
        if (reply && (next == 5 || next == 21))
            risk = 2;
        else if (reply && next > 5 && next < 15)
            risk = 1;
        return Cards::countPlay(g.table, c) * 100 - risk * 20 + Cards::pip(c);
    };
    int best = legal.first();
    for (int c : legal)
        if (value(c) > value(best))
            best = c;
    QString reason;
    const int next = count + Cards::pip(best);
    if (!Cards::countPlay(g.table, best, &reason)) {
        if (legal.size() == 1)
            reason = "Only this card fits under 31.";
        else if (!reply)
            reason = "Your rival cannot reply. Keep small cards to fit near 31.";
        else if (next < 5)
            reason = "Your rival cannot reach 15 in one play.";
        else if (next == 5 || next == 21)
            reason = QString("Watch out for a ten or face card making %1.").arg(next + 10);
        else
            reason = "Save smaller cards for when the count is near 31.";
    }
    return {{"cards", list({best})}, {"count", next}, {"reason", reason}};
}
void CardsClient::finish() {
    if (!usable() || !game.patience() || game.id == "spider")
        return;
    const auto before = moves.size();
    while (!game.finished() && moves.size() < maxMoves) {
        const auto m = game.solo.hint(true);
        if (m.isEmpty() || !game.play(m))
            break;
        moves.append(m);
    }
    // Keep individual undo steps but redraw and save once for the entire run.
    if (moves.size() != before) {
        undone.clear();
        dirty();
    }
}
QJsonObject CardsClient::snapshot() const {
    return {{"enabled", DeviceConfig::enabled("cards")},
            {"active", m_active},
            {"game", game.id},
            {"error", m_problem}};
}
QVariantMap CardsClient::state() const {
    QVariantMap s{{"id", game.id},
                  {"seed", game.seed},
                  {"variant", game.variant},
                  {"solo", game.patience()},
                  {"moves", moves.size()},
                  {"redo", !undone.isEmpty()},
                  {"finished", game.finished()},
                  {"won", game.won()},
                  {"wins", wins},
                  {"played", played},
                  {"streak", streak}};
    if (game.id.isEmpty())
        return s;
    if (game.patience()) {
        QVariantList piles, covered;
        for (auto &p : game.solo.piles)
            piles.append(QVariant(list(p)));
        for (int n : game.solo.covered)
            covered.append(n);
        s["piles"] = piles;
        s["covered"] = covered;
        s["columns"] = game.solo.columns;
        s["progress"] = game.solo.progress();
    } else {
        const auto &g = game.match;
        s["phase"] = g.phase;
        s["autoTurn"] = g.automatic();
        s["turn"] = g.turn;
        s["leader"] = g.leader;
        s["round"] = g.round;
        s["message"] = g.message;
        s["points"] = list(g.points);
        s["hand"] = list(g.hands[0]);
        s["table"] = list(g.table);
        s["taken"] = list(g.taken);
        s["dealer"] = g.dealer;
        if (game.id == "hearts") {
            s["legal"] = list(g.phase == "pass"              ? g.hands[0]
                              : g.phase == "play" && !g.turn ? g.legalHearts(0)
                                                             : Cards::Hand{});
            s["winner"] = g.winner();
            s["broken"] = g.broken;
        } else if (game.id == "gin") {
            const bool ended = g.phase == "round" || game.finished();
            s["stock"] = g.stock.size();
            if (g.turn && g.phase == "drop")
                s["rivalTook"] = g.blocked; // Only the public discard, never a private stock draw.
            s["mine"] = ginHand(ended ? g.result[0] : Cards::arrangeGin(g.hands[0]));
            if (ended) {
                s["rival"] = ginHand(g.result[1]);
                s["winner"] = g.handWinner;
                s["gain"] = g.gain;
            } else if (g.phase == "drop" && !g.turn) {
                s["drawn"] = g.drawn;
                s["blocked"] = g.blocked;
                QVariantMap after;
                for (int c : g.hands[0]) {
                    if (c == g.blocked)
                        continue;
                    auto keep = g.hands[0];
                    keep.removeOne(c);
                    after[QString::number(c)] = ginHand(Cards::arrangeGin(keep));
                }
                s["after"] = after;
            }
        } else if (game.id == "cribbage") {
            s["cut"] = g.phase == "discard" ? -1 : g.cut;
            s["previous"] = list(g.previous);
            s["legal"] = list(g.phase == "discard"          ? g.hands[0]
                              : g.phase == "peg" && !g.turn ? g.legalCrib(0)
                                                            : Cards::Hand{});
            s["opponent"] = g.hands[1].size();
            s["owners"] = list(g.playedBy);
            int n = 0;
            for (auto c : g.table)
                n += Cards::pip(c);
            s["count"] = n;
            if (g.counted >= 0) {
                QVariantList rows;
                int total = 0;
                for (const auto &score : g.scores) {
                    rows.append(QVariantMap{{"kind", score.kind}, {"cards", list(score.cards)},
                                            {"points", score.points}});
                    total += score.points;
                }
                s["breakdown"] = QVariantMap{{"player", g.counted == 2 ? g.dealer : g.counted},
                                             {"crib", g.counted == 2}, {"total", total}, {"rows", rows}};
            }
        } else {
            s["training"] = QVariantMap{{"attempts", training.attempts}, {"correct", training.correct},
                                         {"streak", training.streak}, {"best", training.best},
                                         {"recent", training.recent}, {"retry", training.missSeed != 0},
                                         {"assisted", training.assisted}, {"grading", grading},
                                         {"lastAssisted", training.lastAssisted}};
            auto dealer = g.hands[1];
            if (!game.finished())
                dealer[1] = -1;
            s["house"] = list(dealer);
            s["total"] = Cards::blackjack(g.hands[0]);
            s["houseTotal"] = game.finished() ? Cards::blackjack(dealer) : Cards::blackjack({dealer.first()});
        }
    }
    return s;
}
