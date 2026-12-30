#pragma once
#include <QList>
#include <QStringList>
#include <array>

namespace Cards {
using Hand = QList<int>;
using Move = QList<int>;
inline int suit(int c) { return c / 13; } // Clubs, diamonds, hearts, spades
inline int rank(int c) { return c % 13 + 1; }
inline int pip(int c) { return qMin(rank(c), 10); }
inline bool red(int c) { return suit(c) == 1 || suit(c) == 2; }
inline const QStringList ids{"freecell", "hearts", "gin", "spider", "blackjack", "cribbage"};
Hand deck(quint32 seed, int spiderSuits = 0);
struct CribScore {
    QString kind;
    Hand cards;
    int points;
};
int countHand(Hand hand, int cut = -1, bool crib = false, QList<CribScore> *scores = nullptr);
struct CribDiscard {
    Hand cards;
    int handTotal, cribPoints;
};
QList<CribDiscard> cribDiscards(const Hand &hand, bool ownCrib);
int countPlay(const Hand &run, int next, QString *reason = nullptr);
int blackjack(const Hand &cards);

struct Solitaire {
    // Tableau 0–9, Spider stock and completed runs 10–11 (FreeCell reserves 8–11), foundations 12–15.
    std::array<Hand, 16> piles;
    std::array<int, 10> covered{};
    int columns = 8;
    void deal(const QString &id, quint32 seed, int variant);
    bool legal(int from, int at, int to) const;
    bool apply(const Move &move);
    Move hint(bool finish = false) const;
    bool won() const;
    int progress() const;
};

struct GinLayout {
    QList<Hand> melds;
    Hand loose, laidOff;
    int deadwood = 0;
};
GinLayout arrangeGin(Hand cards, const QList<Hand> &targets = {});

struct Match {
    Hand hands[4], table, points{0, 0, 0, 0}, taken{0, 0, 0, 0};
    Hand kept[2], crib, previous{0, 0}, playedBy;
    int counted = -1; // 0 and 1 are the two hands, 2 is the crib.
    QList<CribScore> scores;
    QString phase, message;
    int turn = 0, round = 0, leader = 0, cut = -1, dealer = 1, last = -1, go = -1, stake = 1;
    bool broken = false;
    bool legacyHearts = false; // Only while replaying pre-defence saves.
    void deal(const QString &id, quint32 seed);
    bool hearts(const Move &move, bool easy);
    Hand legalHearts(int player) const;
    int winner() const;
    bool cribbage(const Move &move, bool easy);
    Hand legalCrib(int player) const;
    void award(int player, int value);
    Hand stock;
    int drawn = -1, blocked = -1, knocker = -1, handWinner = -1, gain = 0;
    GinLayout result[2];
    void dealGin(const Hand &pack);
    bool gin(const Move &move, bool easy);
    void scoreGin(bool knock);
    bool twentyOne(const Move &move);
    void settle();
    bool automatic() const;
};

struct Game {
    QString id;
    int seed = 0, variant = 1;
    Solitaire solo;
    Match match;
    bool patience() const { return id == "freecell" || id == "spider"; }
    bool finished() const { return patience() ? solo.won() : match.phase == "over"; }
    bool won() const;
    bool start(const QString &game, int number, int option);
    bool play(const Move &move);
};
} // namespace Cards
