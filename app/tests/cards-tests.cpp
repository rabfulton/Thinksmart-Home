#include "../cards/blackjackcoach.h"
#include "../cards/cardsclient.h"
#include "../deviceconfig.h"
#include <QtTest>
using namespace Cards;
class CardsTests : public QObject {
    Q_OBJECT
    QTemporaryDir dir;
private slots:
    void initTestCase() {
        QVERIFY(dir.isValid());
        QStandardPaths::setTestModeEnabled(true);
        qputenv("THINKSMART_DEVICE_CONFIG", dir.filePath("device.json").toUtf8());
        qputenv("THINKSMART_DASHBOARD_CONFIG", dir.filePath("dashboard.json").toUtf8());
        qputenv("THINKSMART_CARDS_DIR", dir.filePath("cards").toUtf8());
        DeviceConfig::reload();
        CardsClient client;
        client.setActive(true);
        client.open("freecell");
        QVERIFY(!client.active());
        QVERIFY(!QFile::exists(dir.filePath("cards")));
        QFile file(DeviceConfig::path());
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(R"({"modules":{"cards":true}})");
        file.close();
        DeviceConfig::reload();
        QVERIFY(DeviceConfig::enabled("cards"));
    }
    void deals() {
        for (auto id : {"freecell", "spider"}) {
            Game g;
            QVERIFY(g.start(id, 7, 1));
            auto &s = g.solo;
            for (int i = 0; i < 120; ++i) {
                Hand all;
                for (auto &p : s.piles)
                    all += p;
                std::sort(all.begin(), all.end());
                auto expect = deck(7, s.columns == 10 ? 1 : 0);
                std::sort(expect.begin(), expect.end());
                QCOMPARE(all, expect);
                auto hint = s.hint();
                if (hint.isEmpty())
                    break;
                QVERIFY(g.play(hint));
            }
        }
    }
    void capacity() {
        Solitaire s;
        s.piles[0] = {4, 16, 2};
        s.piles[1] = {18};
        for (int i = 2; i < 12; ++i)
            s.piles[i] = {30 + i};
        QVERIFY(!s.legal(0, 0, 1));
        s.piles[8].clear();
        QVERIFY(!s.legal(0, 0, 1));
        s.piles[2].clear();
        QVERIFY(s.legal(0, 0, 1));
        QVERIFY(!s.legal(0, 0, 2));
        QVERIFY(!s.legal(0, 0, 8));
        QVERIFY(s.legal(0, 2, 8));
        QVERIFY(!s.legal(99, 0, 2));
        QVERIFY(!s.legal(0, -1, 2));
        s.piles[3] = {0};
        QVERIFY(s.apply({3, 0, 12}));
        QVERIFY(!s.legal(12, 0, 3));
    }
    void spiderRows() {
        Solitaire s;
        s.deal("spider", 21, 4);
        s.piles[0].clear();
        QVERIFY(!s.apply({-1}));
        s = {};
        s.columns = 10;
        s.piles[1] = {7, 6};
        s.piles[2] = {18, 4};
        QVERIFY(!s.legal(2, 0, 1));
        s.piles[0] = {0};
        s.piles[1] = {22, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1};
        s.covered[1] = 1;
        QVERIFY(s.apply({0, 0, 1}));
        QCOMPARE(s.progress(), 1);
        QCOMPARE(s.covered[1], 0);
    }
    void ginMelds() {
        QCOMPARE(arrangeGin({0, 1, 2, 11, 12}).deadwood, 20);
        QCOMPARE(arrangeGin({0, 11, 12}).deadwood, 21);
        QCOMPARE(arrangeGin({6, 19, 32, 45}).deadwood, 0);
        // Break a four-card run to use the last card in a set.
        QCOMPARE(arrangeGin({0, 1, 2, 3, 16, 29}).deadwood, 0);
        QCOMPARE(arrangeGin({1, 2, 3, 16, 29}).deadwood, 5);
        const auto defence = arrangeGin({2, 3, 7, 47, 10}, {{4, 5, 6}, {8, 21, 34}});
        QCOMPARE(defence.deadwood, 10);
        QCOMPARE(defence.laidOff.size(), 4);
        QCOMPARE(arrangeGin({2, 7}, {{4, 5, 6}}).deadwood, 3);
    }
    void ginScoring() {
        Match m;
        m.hands[0] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 22};
        m.hands[1] = {9, 13, 14, 15, 16, 17, 18, 19, 20, 21};
        m.scoreGin(true);
        QCOMPARE(m.result[1].laidOff, Hand{9});
        QCOMPARE(m.handWinner, 1);
        QCOMPARE(m.gain, 35);
        m.hands[0].last() = 9;
        m.hands[1].first() = 10;
        m.points[0] = 65;
        m.scoreGin(true);
        QVERIFY(m.result[1].laidOff.isEmpty());
        QCOMPARE(m.gain, 35);
        QCOMPARE(m.points[0], 100);
        QCOMPARE(m.phase, QString("over"));
        m = {};
        m.hands[0] = {0, 1, 2, 6};
        m.hands[1] = {13, 14, 15, 32};
        m.scoreGin(true);
        QCOMPARE(m.gain, 25);
        QCOMPARE(m.handWinner, 1);
        m.hands[1].last() = 33;
        m.scoreGin(true);
        QCOMPARE(m.gain, 1);
        QCOMPARE(m.handWinner, 0);
    }
    void ginTurns() {
        Game g;
        QVERIFY(g.start("gin", 36, 1));
        auto &m = g.match;
        QCOMPARE(m.stock.size(), 31);
        QVERIFY(!g.play({0}));
        const int up = m.table.last();
        QVERIFY(g.play({1}));
        QVERIFY(!g.play({up}));
        QVERIFY(!g.play({35, 1}));
        QCOMPARE(m.hands[0].size(), 11);
        QVERIFY(g.play({35}));
        QVERIFY(!g.play({0}));
        QVERIFY(g.play({-1}));
        QVERIFY(g.play({-1}));
        QCOMPARE(m.turn, 0);
        QVERIFY(g.start("gin", 111, 1));
        QVERIFY(g.play({1}));
        QVERIFY(g.play({46, 1}));
        QCOMPARE(m.result[0].deadwood, 10);
        QVERIFY(g.play({-2}));
        QCOMPARE(m.dealer, 0);
        QVERIFY(g.start("gin", 7470, 1));
        QVERIFY(g.play({1}));
        QVERIFY(g.play({25, 1}));
        QCOMPARE(m.result[0].deadwood, 0);
        QCOMPARE(m.gain, 25 + m.result[1].deadwood);
        QVERIFY(g.start("gin", 42, 1));
        m.phase = "stock";
        m.stock = m.stock.mid(0, 3);
        QVERIFY(!g.play({1}));
        QVERIFY(g.play({0}));
        QVERIFY(g.play({m.drawn}));
        QCOMPARE(m.phase, QString("round"));
        QCOMPARE(m.gain, 0);
        QVERIFY(g.play({-2}));
        QCOMPARE(m.dealer, 1);
    }
    void ginReplay() {
        CardsClient client;
        client.setActive(true);
        client.open("gin");
        client.start(42, 2);
        QVERIFY(client.act({2}));
        QVERIFY(client.act({-1}));
        QVERIFY(!client.state().contains("drawn"));
        QVERIFY(!client.state().contains("rival"));
        if (client.state()["autoTurn"].toBool())
            QVERIFY(client.act({-1}));
        QVERIFY(client.act({0}));
        auto state = client.state();
        QCOMPARE(state["after"].toMap().size(), 11);
        client.menu();
        client.open("gin");
        QCOMPARE(client.state(), state);
    }
    void ginGames() {
        for (int seed = 1; seed <= 12; ++seed) {
            Game g;
            QVERIFY(g.start("gin", seed, 1 + seed % 2));
            const auto &m = g.match;
            for (int i = 0; i < 1500 && !g.finished(); ++i) {
                Hand deck = m.hands[0] + m.hands[1] + m.stock + m.table;
                std::sort(deck.begin(), deck.end());
                QCOMPARE(deck.size(), 52);
                for (int j = 0; j < 52; ++j)
                    QCOMPARE(deck[j], j);
                Move move{-1};
                if (m.phase == "round")
                    move = {-2};
                else if (!m.turn) {
                    if (m.phase == "drop") {
                        const auto layout = arrangeGin(m.hands[0]);
                        const int card = layout.loose.value(0, m.hands[0].first());
                        move = {card};
                        if (layout.deadwood <= 10 && !layout.loose.isEmpty())
                            move.append(1);
                    } else
                        move = {m.phase == "offer" ? 2 : 0};
                }
                QVERIFY2(g.play(move), qPrintable(m.phase));
            }
            QVERIFY(g.finished());
        }
    }
    void scoring() {
        QCOMPARE(countHand({4, 17, 30, 49}, 43), 29);
        QCOMPARE(countHand({0, 13, 1, 2}, 35), 12);
        QCOMPARE(countHand({0, 1, 2, 3}, 25) - countHand({0, 1, 2, 3}, 25, true), 4);
        QCOMPARE(countPlay({4, 17}, 30), 8);
        QCOMPARE(countPlay({6, 4}, 5), 3);
        QCOMPARE(countPlay({9, 22, 8}, 1), 2);
        QCOMPARE(blackjack({0, 13, 35}), 12);
        QCOMPARE(blackjack({0, 13, 8}), 21);
        Match m;
        m.phase = "bet";
        m.hands[0] = {7, 6};
        m.hands[1] = {0, 5};
        m.hands[2] = {12};
        QVERIFY(m.twentyOne({0}));
        QCOMPARE(m.points[0], -2);
        QCOMPARE(m.hands[1].size(), 2);
    }
    void cribbageBreakdown() {
        QList<CribScore> rows;
        QCOMPARE(countHand({3, 4, 5, 23}), 7); // Two fifteens and a run before the starter.
        QCOMPARE(countHand({0, 1, 2, 10}), 9); // Flush, run and fifteen, no nobs.
        QCOMPARE(countHand({4, 17, 30, 49}, 43, false, &rows), 29);
        QMap<QString, int> scores;
        for (const auto &row : rows)
            scores[row.kind] += row.points;
        QCOMPARE(scores["fifteen"], 16);
        QCOMPARE(scores["pair"], 12);
        QCOMPARE(scores["nobs"], 1);
        auto cardsFor = [&](const QString &kind) {
            for (const auto &row : rows)
                if (row.kind == kind)
                    return row.cards;
            return Hand{};
        };
        QCOMPARE(cardsFor("nobs"), Hand({43, 49}));
        QCOMPARE(rows.size(), 10);
        QCOMPARE(cardsFor("pair"), Hand({4, 17, 30, 43}));
        QCOMPARE(countHand({0, 13, 1, 14}, 26, false, &rows), 8);
        QCOMPARE(rows.size(), 2);
        QCOMPARE(rows[0].cards, Hand({0, 13, 26}));
        QCOMPARE(rows[0].points, 6);
        QCOMPARE(rows[1].cards, Hand({1, 14}));
        QCOMPARE(rows[1].points, 2);

        // The same cards score both a fifteen and a run. The second five
        // makes a distinct copy of each, as well as a pair.
        QCOMPARE(countHand({3, 4, 17, 5}, 12, false, &rows), 16);
        QList<Hand> runs, fifteens;
        for (const auto &row : rows) {
            if (row.kind == "run") runs.append(row.cards);
            if (row.kind == "fifteen") fifteens.append(row.cards);
        }
        QCOMPARE(runs.size(), 2);
        for (int five : {4, 17}) {
            QVERIFY(runs.contains({3, five, 5}));
            QVERIFY(fifteens.contains({3, five, 5}));
            QVERIFY(fifteens.contains({five, 12}));
        }
        countHand({0, 1, 2, 3}, 4, true, &rows);
        QCOMPARE(cardsFor("flush"), Hand({0, 1, 2, 3, 4}));
        QCOMPARE(rows.size(), 3); // One fifteen, only the longest run, one flush.
        countHand({0, 1, 2, 3}, 25, false, &rows);
        QCOMPARE(cardsFor("flush"), Hand({0, 1, 2, 3}));
        countHand({0, 1, 2, 3}, 25, true, &rows);
        for (const auto &row : rows)
            QVERIFY(row.kind != "flush");
        QString reason;
        QCOMPARE(countPlay({3, 5}, 4, &reason), 5);
        QVERIFY(reason.contains("15") && reason.contains("Run"));
        QCOMPARE(countPlay({4, 17}, 30, &reason), 8);
        QVERIFY(reason.contains("Three of a kind"));
    }
    void cribbageHints() {
        const Hand hand{0, 13, 4, 17, 9, 12};
        for (bool own : {false, true}) {
            const auto choices = cribDiscards(hand, own);
            QCOMPARE(choices.size(), 15);
            int last = 10000;
            for (const auto &d : choices) {
                Hand keep = hand;
                QCOMPARE(d.cards.size(), 2);
                for (int c : d.cards)
                    QVERIFY(keep.removeOne(c));
                int total = 0;
                for (int c = 0; c < 52; ++c)
                    if (!hand.contains(c))
                        total += countHand(keep, c);
                QCOMPARE(d.handTotal, total);
                QCOMPARE(d.cribPoints, countPlay({d.cards[0]}, d.cards[1]));
                const int value = total + (own ? 46 : -46) * d.cribPoints;
                QVERIFY(value <= last);
                last = value;
            }
        }
        CardsClient client;
        client.setActive(true);
        client.open("cribbage");
        client.start(26, 1);
        client.preference("cribTrainer", 0);
        QVERIFY(client.cribHint().isEmpty());
        client.preference("cribTrainer", 1);
        const auto initial = client.state();
        QCOMPARE(client.cribHint()["choices"].toList().size(), 15);
        QCOMPARE(client.state(), initial);
        QVERIFY(client.act(client.cribHint()["cards"].toList()));
        while (client.state()["phase"] == "peg") {
            const auto state = client.state();
            const auto hint = client.cribHint();
            QCOMPARE(client.state(), state);
            const auto legal = state["legal"].toList();
            if (state["turn"].toInt()) {
                QVERIFY(hint.isEmpty());
                QVERIFY(client.act({-1}));
            } else if (legal.isEmpty()) {
                QVERIFY(hint["reason"].toString().contains("Go"));
                QVERIFY(client.act({-1}));
            } else {
                const auto cards = hint["cards"].toList();
                QCOMPARE(cards.size(), 1);
                QVERIFY(legal.contains(cards.first()));
                Hand table;
                for (auto c : state["table"].toList())
                    table.append(c.toInt());
                for (auto c : legal)
                    QVERIFY(countPlay(table, cards.first().toInt()) >= countPlay(table, c.toInt()));
                QCOMPARE(hint["count"].toInt(), state["count"].toInt() + pip(cards.first().toInt()));
                QVERIFY(client.act(cards));
            }
        }
        QVERIFY(client.cribHint().isEmpty());
    }
    void cribbageCountingOrder() {
        Match m;
        m.phase = "count";
        m.dealer = 0;
        m.turn = 1;
        m.kept[1] = {4, 17, 30, 49};
        m.kept[0] = {0, 1, 2, 3};
        m.crib = {6, 7, 9, 10};
        m.cut = 43;
        m.points[1] = 100;
        QVERIFY(m.cribbage({-1}, false));
        QCOMPARE(m.counted, 1);
        QCOMPARE(m.points[1], 129);
        QCOMPARE(m.scores.size(), 10);
        QCOMPARE(m.phase, QString("over"));
        QVERIFY(!m.cribbage({-1}, false));
        m.deal("cribbage", 1);
        QCOMPARE(m.counted, -1);
        QVERIFY(m.scores.isEmpty());
    }
    void blackjackStrategy() {
        // Independent enumeration over each possible hole card, then each draw.
        auto sixteen = adviseBlackjack({9, 5}, 22);
        QCOMPARE(sixteen.best, 1);
        QCOMPARE(sixteen.values[0], -0.5429518538245026);
        QCOMPARE(sixteen.values[1], -0.5069292425788110);
        QCOMPARE(sixteen.bust, 0.5907407407407408);
        auto eleven = adviseBlackjack({4, 5}, 18);
        QCOMPARE(eleven.best, 2);
        QCOMPARE(eleven.values[2], 0.7613917040465323);
        QCOMPARE(eleven.bust, 0.);
        auto soft = adviseBlackjack({0, 6}, 13);
        QCOMPARE(soft.best, 0);
        QCOMPARE(soft.values[0], -0.10101460164780805);
        QCOMPARE(soft.values[1], -0.1083856045218006);
        auto drawn = adviseBlackjack({2, 3, 4}, 16);
        QCOMPARE(drawn.best, 0);
        QCOMPARE(drawn.values[1], -0.18170984582325497);
        QCOMPARE(adviseBlackjack({9, 5}, 18).best, 0);
        QVERIFY(adviseBlackjack({0, 13}, 14).best != 0);
    }
    void blackjackReview() {
        CardsClient client;
        QSignalSpy advice(&client, &CardsClient::adviceReady);
        client.setActive(true);
        client.open("blackjack");
        client.start(9, 1);
        auto initial = client.state();
        QVERIFY(!initial["finished"].toBool());
        client.requestAdvice(0);
        QTRY_COMPARE(advice.size(), 1);
        auto hint = advice.takeFirst().first().toMap();
        QCOMPARE(hint["hand"], initial["hand"]);
        QCOMPARE(hint["choice"].toInt(), -1);
        QCOMPARE(hint["scores"].toList().size(), 3);
        QVERIFY(client.state()["training"].toMap()["assisted"].toBool());
        QCOMPARE(client.state()["hand"], initial["hand"]);
        QCOMPARE(client.state()["moves"], initial["moves"]);
        client.requestAdvice(0);
        QVERIFY(client.act({2}));
        QTRY_VERIFY(client.state()["finished"].toBool());
        client.requestAdvice(0);
        QTRY_COMPARE(advice.size(), 1);
        auto review = advice.takeFirst().first().toMap();
        QCOMPARE(review["choice"].toInt(), 2);
        QCOMPARE(review["hand"], hint["hand"]);
        QCOMPARE(review["up"], hint["up"]);
        QCOMPARE(review["scores"], hint["scores"]);
        client.requestAdvice(-1);
        client.requestAdvice(1);
        client.setActive(false);
        client.requestAdvice(0);
        QTest::qWait(40);
        QVERIFY(advice.isEmpty());
    }
    void blackjackTraining() {
        BlackjackTraining session;
        for (int i = 0; i < 12; ++i)
            session.record(i != 8, 9, 0);
        QCOMPARE(session.attempts, 12);
        QCOMPARE(session.correct, 11);
        QCOMPARE(session.best, 8);
        QCOMPARE(session.streak, 3);
        QCOMPARE(session.recent, "1111110111");
        session.assisted = true;
        session.record(false, 2, 0);
        QCOMPARE(session.attempts, 12);
        QCOMPARE(session.streak, 3);
        QCOMPARE(session.missSeed, 9);
        auto invalid = session.save();
        invalid["missDecision"] = 200;
        QVERIFY(!session.restore(invalid));

        CardsClient client;
        client.setActive(true);
        client.open("blackjack");
        auto stats = [&]() { return client.state()["training"].toMap(); };
        int baseline = stats()["attempts"].toInt();
        int hits = stats()["correct"].toInt();
        QSignalSpy mistakes(&client, &CardsClient::correctionReady);
        QSignalSpy advice(&client, &CardsClient::adviceReady);
        client.start(1, 1);
        // Soft 18 against a queen. The best play is Hit.
        const auto hand = client.state()["hand"];
        QVERIFY(client.act({0}));
        QVERIFY(!client.act({0}));
        QTRY_COMPARE(mistakes.size(), 1);
        auto miss = mistakes.first().first().toMap();
        QCOMPARE(miss["hand"], hand);
        QCOMPARE(miss["best"].toInt(), 1);
        QCOMPARE(miss["choice"].toInt(), 0);
        QCOMPARE(stats()["attempts"].toInt(), baseline + 1);
        QCOMPARE(stats()["correct"].toInt(), hits);
        QCOMPARE(stats()["streak"].toInt(), 0);
        client.start(1, 1);
        QVERIFY(client.act({1}));
        QTRY_COMPARE(client.state()["moves"].toInt(), 1);
        QCOMPARE(stats()["correct"].toInt(), hits + 1);
        QCOMPARE(stats()["streak"].toInt(), 1);
        QVERIFY(!client.act({2}));
        auto current = client.state();
        client.retryMistake();
        QTRY_COMPARE(advice.size(), 1);
        QCOMPARE(advice.first().first().toMap()["hand"], hand);
        QCOMPARE(client.state(), current);
        client.requestAdvice(1);
        QTRY_COMPARE(advice.size(), 2);
        QVERIFY(stats()["assisted"].toBool());
        const auto saved = client.state();
        client.menu();
        client.open("blackjack");
        QCOMPARE(client.state(), saved);
        QVERIFY(client.act({0}));
        QTRY_VERIFY(client.state()["finished"].toBool());
        QCOMPARE(stats()["attempts"].toInt(), baseline + 2);
        QCOMPARE(stats()["streak"].toInt(), 1);
        QVERIFY(!stats()["assisted"].toBool());
        // The dealer busts, but standing on 14 is still a miss. This one was hinted.
        QVERIFY(client.state()["won"].toBool());
        client.start(1, 1);
        QVERIFY(client.act({0}));
        client.start(9, 1);
        QTest::qWait(80);
        QCOMPARE(stats()["attempts"].toInt(), baseline + 2);
        QCOMPARE(client.state()["moves"].toInt(), 0);
    }
    void legacyBlackjack() {
        const auto path = dir.filePath("cards/blackjack.json");
        QDir().mkpath(QFileInfo(path).path());
        QFile save(path);
        QVERIFY(save.open(QIODevice::WriteOnly));
        save.write(R"({"version":1,"game":"blackjack","seed":1,"variant":1,"moves":[[1]],"played":4,"wins":2,"streak":1})");
        save.close();
        CardsClient client;
        client.setActive(true);
        client.open("blackjack");
        QCOMPARE(client.state()["moves"].toInt(), 1);
        QCOMPARE(client.state()["total"].toInt(), 14);
        QCOMPARE(client.state()["training"].toMap()["attempts"].toInt(), 0);
        QVERIFY(client.act({0}));
        QTRY_VERIFY(client.state()["finished"].toBool());
        QVERIFY(client.state()["won"].toBool());
        QCOMPARE(client.state()["wins"].toInt(), 3);
        const auto training = client.state()["training"].toMap();
        QCOMPARE(training["attempts"].toInt(), 1);
        QCOMPARE(training["correct"].toInt(), 0);
        client.menu();
        client.open("blackjack");
        QCOMPARE(client.state()["training"].toMap(), training);
        QSignalSpy advice(&client, &CardsClient::adviceReady);
        client.retryMistake();
        QTRY_COMPARE(advice.size(), 1);
        auto sample = advice.first().first().toMap();
        QCOMPARE(sample["total"].toInt(), 14);
        QCOMPARE(sample["best"].toInt(), 1);
        QCOMPARE(sample["scores"].toList().size(), 2);
    }
    void heartsRules() {
        Match m;
        m.hands[0] = {1, 9, 26, 50};
        QCOMPARE(m.legalHearts(0), Hand{1});
        m.hands[0].removeOne(1);
        QVERIFY(!m.legalHearts(0).contains(26));
        m.table = {3};
        QCOMPARE(m.legalHearts(0), Hand{9});
        m.phase = "collect";
        m.table = {0, 50, 26, 27};
        m.taken[0] = 11;
        m.hands[0].clear();
        QVERIFY(m.hearts({-1}, false));
        QCOMPARE(m.points, Hand({0, 26, 26, 26}));
    }
    void heartsDefence() {
        Match m;
        m.phase = "play";
        m.broken = true;
        m.turn = 1;
        m.taken = {16, 0, 0, 0};
        auto reply = [](Match sample, bool easy = false) {
            return sample.hearts({-1}, easy) ? sample.table.last() : -1;
        };
        m.table = {34}; // Beat the nine of hearts rather than ducking.
        m.hands[1] = {27, 38};
        QCOMPARE(reply(m), 38);
        QCOMPARE(reply(m, true), 27);
        m.taken = {15, 0, 1, 0};
        QCOMPARE(reply(m), 27); // Two players have points. The threat has passed.
        m.taken = {0, 0, 0, 7};
        m.leader = 3;
        m.table = {0, 10};
        m.hands[1] = {17, 26, 50};
        QCOMPARE(reply(m), 17); // Don't dump the queen on another opponent's sweep.
        m.hands[1] = {27, 26};
        QCOMPARE(reply(m), 27); // Keep the ace for later.
        m.table.clear();
        m.leader = 1;
        m.hands[1] = {2, 26};
        QCOMPARE(reply(m), 26);
        m.leader = 2;
        m.table = {40, 44, 51};
        m.hands[1] = {41, 50};
        m.taken = {1, 0, 0, 1};
        QCOMPARE(reply(m), 50); // Safe to drop the queen under the king.
        m.table = {40, 44, 45};
        QCOMPARE(reply(m), 41); // Don't take the queen on a clean trick.
        m.taken = {12, 0, 0, 0};
        QCOMPARE(reply(m), 50); // Paying 13 now can prevent 26.
    }
    void heartsLegacyReplay() {
        Game original;
        QVERIFY(original.start("hearts", 1, 1));
        original.match.legacyHearts = true;
        const auto pass = original.match.hands[0].mid(0, 3);
        QVERIFY(original.play(pass));
        QVERIFY(original.match.hands[0].contains(26)); // Old opponents passed the ace.
        QJsonArray cards;
        for (int c : pass)
            cards.append(c);
        QJsonObject save{{"version", 1}, {"game", "hearts"}, {"seed", 1}, {"variant", 1},
                         {"moves", QJsonArray{cards}}, {"played", 0}, {"wins", 0}, {"streak", 0}};
        QVERIFY(QDir().mkpath(dir.filePath("cards")));
        QFile file(dir.filePath("cards/hearts.json"));
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write(QJsonDocument(save).toJson());
        file.close();
        CardsClient client;
        client.setActive(true);
        client.open("hearts");
        QVERIFY(client.state()["hand"].toList().contains(26));
        for (int i = 0; i < 65; ++i) {
            const auto state = client.state();
            QVERIFY(client.act({state["autoTurn"].toBool() ? QVariant(-1) : state["legal"].toList().first()}));
        }
        const auto result = client.state();
        QCOMPARE(result["phase"].toString(), QString("round"));
        client.menu();
        client.open("hearts");
        QCOMPARE(client.state(), result);
        client.start(1, 1);
        QVERIFY(client.act(QVariantList{pass[0], pass[1], pass[2]}));
        QVERIFY(!client.state()["hand"].toList().contains(26));
        auto fresh = client.state();
        client.menu();
        client.open("hearts");
        QCOMPARE(client.state(), fresh);
    }
    void matches() {
        for (auto id : {"hearts", "cribbage", "blackjack"})
            for (int seed = 1; seed <= 30; ++seed) {
                Game g;
                QVERIFY(g.start(id, seed, 1));
                auto &m = g.match;
                for (int i = 0; i < 2000 && !g.finished(); ++i) {
                    Move a{-1};
                    if (m.phase == "pass")
                        a = m.hands[0].mid(0, 3);
                    if (m.phase == "discard")
                        a = m.hands[0].mid(0, 2);
                    if (m.phase == "round")
                        a = {-2};
                    if (m.phase == "bet")
                        a = {seed % 3};
                    if (m.phase == "play" && !m.turn)
                        a = {m.legalHearts(0).first()};
                    if (m.phase == "peg" && !m.turn)
                        a = {m.legalCrib(0).value(0, -1)};
                    QVERIFY2(g.play(a), qPrintable(g.id + " " + m.phase));
                }
                QVERIFY(g.finished());
            }
    }
    void resumeOpponents() {
        for (auto id : {"hearts", "cribbage", "blackjack"}) {
            CardsClient client;
            client.setActive(true);
            client.open(id);
            client.start(9, 1);
            auto hand = client.state()["hand"].toList();
            if (QString(id) == "blackjack") {
                QCOMPARE(client.state()["house"].toList().last().toInt(), -1);
                QVERIFY(client.act({2}));
                QTRY_VERIFY(client.state()["finished"].toBool());
            } else {
                QVERIFY(!client.act({hand[0], hand[0]}));
                QVERIFY(client.act(hand.mid(0, QString(id) == "hearts" ? 3 : 2)));
                if (client.state()["autoTurn"].toBool())
                    QVERIFY(client.act({-1}));
            }
            auto saved = client.state();
            client.setActive(false);
            CardsClient restored;
            restored.setActive(true);
            restored.open(id);
            QCOMPARE(restored.state(), saved);
        }
    }
    void finishAndRecord() {
        Solitaire s;
        for (int i = 0; i < 4; i++) {
            for (int c = 0; c < 12; ++c)
                s.piles[12 + i].append(i * 13 + c);
            s.piles[i].append(i * 13 + 12);
        }
        for (int n = 0; n < 4; n++)
            QVERIFY(s.apply(s.hint(true)));
        QVERIFY(s.won());
        QVERIFY(!s.apply({0, 0, 12}));
        Match m;
        m.phase = "peg";
        m.hands[0] = {4};
        m.hands[1] = {8};
        m.points[0] = 120;
        m.table = {9};
        QVERIFY(m.cribbage({4}, false));
        QCOMPARE(m.phase, QString("over"));
    }
    void resume() {
        CardsClient client;
        client.setActive(true);
        client.open("spider");
        client.start(42, 2);
        QVERIFY(client.act({-1}));
        auto state = client.state();
        client.undo();
        client.redo();
        QCOMPARE(client.state(), state);
        client.menu();
        QVERIFY(!client.act({-1}));
        client.open("spider");
        QCOMPARE(client.state(), state);
        client.setActive(false);
        QVERIFY(!client.act({-1}));
        client.setActive(true);
        client.menu();
        QFile f(dir.filePath("cards/spider.json"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("bad");
        f.close();
        client.open("spider");
        QVERIFY(!client.problem().isEmpty());
        client.start(1, 1);
        client.menu();
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.readAll(), QByteArray("bad"));
    }
};
QTEST_GUILESS_MAIN(CardsTests)
#include "cards-tests.moc"
