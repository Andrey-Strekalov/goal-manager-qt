#include <QFile>
#include <QJsonObject>
#include <QTemporaryDir>
#include <algorithm>
#include <QtTest>

#include "goalcalculator.h"
#include "goaldatabase.h"
#include "goalvalidator.h"
#include "projectio.h"

namespace {
StoredGoal sample(QString title = QStringLiteral("Цель <1> & шаг")) {
    return {title, QDate(2026, 12, 31),
            {QJsonObject{{"title", QStringLiteral("Шаг & контроль")}, {"done", true}},
             QJsonObject{{"title", QStringLiteral("Проверить")}, {"done", false}}}};
}
}

// Проверяет валидацию, вычисления и контракт хранения проекта.
class CoreTests : public QObject {
    Q_OBJECT

private slots:
    void validatesGoals() {
        const QDate today = QDate::currentDate();
        QVERIFY(!GoalValidator::validateGoal(QStringLiteral("  "), today).first);
        QVERIFY(!GoalValidator::validateGoal(QStringLiteral("Цель"), {}).first);
        QVERIFY(!GoalValidator::validateGoal(QStringLiteral("Цель"), today.addDays(-1)).first);
        QVERIFY(GoalValidator::validateGoal(QStringLiteral("Цель"), today).first);
        QVERIFY(GoalValidator::validateGoal(QStringLiteral("Цель"), today.addDays(-1), true).first);
        QVERIFY(GoalValidator::validateGoal(QStringLiteral("Цель"), today.addDays(7)).first);
    }

    void validatesProgress() {
        QVERIFY(!GoalValidator::validateProgress(-1).first);
        QVERIFY(GoalValidator::validateProgress(0).first);
        QVERIFY(GoalValidator::validateProgress(100).first);
        QVERIFY(!GoalValidator::validateProgress(101).first);
    }

    void calculatesProgressAndDeadlines() {
        Goal goal{};
        QCOMPARE(GoalCalculator::calculateProgress(goal), 0);
        goal.steps = {{1, QStringLiteral("Первый"), true}, {2, QStringLiteral("Второй"), false}};
        QCOMPARE(GoalCalculator::calculateProgress(goal), 50);
        goal.steps[1].isCompleted = true;
        QCOMPARE(GoalCalculator::calculateProgress(goal), 100);
        const QDate today = QDate::currentDate();
        QCOMPARE(GoalCalculator::daysUntilDeadline(today.addDays(3)), 3);
        QVERIFY(GoalCalculator::isOverdue(today.addDays(-1)));
        QVERIFY(!GoalCalculator::isOverdue(today));
    }

    void roundTrip_data() {
        QTest::addColumn<bool>("xml");
        QTest::addColumn<bool>("empty");
        QTest::newRow("JSON") << false << false;
        QTest::newRow("XML") << true << false;
        QTest::newRow("empty JSON") << false << true;
        QTest::newRow("empty XML") << true << true;
    }

    void roundTrip() {
        QFETCH(bool, xml);
        QFETCH(bool, empty);
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(xml ? QStringLiteral("goals.xml") : QStringLiteral("goals.json"));
        const QList<StoredGoal> original = empty ? QList<StoredGoal>{} : QList<StoredGoal>{sample()};
        const IoResult saved = xml ? ProjectIO::exportXml(original, path) : ProjectIO::exportJson(original, path);
        QVERIFY2(saved.ok, qPrintable(saved.error));
        QVERIFY(saved.bytes > 0);
        QList<StoredGoal> restored{sample("seed")};
        const IoResult loaded = xml ? ProjectIO::importXml(path, &restored) : ProjectIO::importJson(path, &restored);
        QVERIFY2(loaded.ok, qPrintable(loaded.error));
        QCOMPARE(restored.size(), original.size());
        if (!empty) {
            QCOMPARE(restored.front().title, original.front().title);
            QCOMPARE(restored.front().deadline, original.front().deadline);
            QCOMPARE(restored.front().steps, original.front().steps);
        }
    }

    void rejectsMalformedInput_data() {
        QTest::addColumn<QByteArray>("bytes");
        QTest::addColumn<bool>("xml");
        QTest::newRow("broken JSON") << QByteArray("{") << false;
        QTest::newRow("JSON missing goals") << QByteArray(R"({"formatVersion":1})") << false;
        QTest::newRow("JSON wrong goals type") << QByteArray(R"({"formatVersion":1,"goals":{}})") << false;
        QTest::newRow("JSON partial goal list") << QByteArray(
            R"({"formatVersion":1,"goals":[{"title":"A","deadline":"2026-12-31"},{"title":"B","deadline":"invalid"}]})") << false;
        QTest::newRow("JSON invalid steps object") << QByteArray(
            R"({"formatVersion":1,"goals":[{"title":"A","deadline":"2026-12-31","steps":{}}]})") << false;
        QTest::newRow("JSON invalid step state") << QByteArray(
            R"({"formatVersion":1,"goals":[{"title":"A","deadline":"2026-12-31","steps":[{"title":"B","done":"false"}]}]})") << false;
        QTest::newRow("XML invalid step state") << QByteArray(
            R"(<project version="1"><goals><goal><title>A</title><deadline>2026-12-31</deadline><step done="x">B</step></goal></goals></project>)") << true;
        QTest::newRow("XML step without title") << QByteArray(
            R"(<project version="1"><goals><goal><title>A</title><deadline>2026-12-31</deadline><step done="0"> </step></goal></goals></project>)") << true;
        QTest::newRow("broken XML") << QByteArray("<project version=\"1\"><goals>") << true;
        QTest::newRow("XML wrong root") << QByteArray("<foo version=\"1\"><goals/></foo>") << true;
        QTest::newRow("XML wrong version") << QByteArray("<project version=\"2\"><goals/></project>") << true;
        QTest::newRow("XML bad goal") << QByteArray("<project version=\"1\"><goals><goal/></goals></project>") << true;
    }

    void rejectsMalformedInput() {
        QFETCH(QByteArray, bytes);
        QFETCH(bool, xml);
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        QFile file(directory.filePath(QStringLiteral("input")));
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(bytes), bytes.size());
        file.close();
        QList<StoredGoal> output{sample("unchanged")};
        const IoResult result = xml ? ProjectIO::importXml(file.fileName(), &output)
                                    : ProjectIO::importJson(file.fileName(), &output);
        QVERIFY(!result.ok);
        QVERIFY(!result.error.isEmpty());
        QCOMPARE(output.size(), 1);
        QCOMPARE(output.front().title, QStringLiteral("unchanged"));
    }

    void readsLegacyJsonWithoutSteps() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        QFile file(directory.filePath(QStringLiteral("legacy.json")));
        QVERIFY(file.open(QIODevice::WriteOnly));
        const QByteArray bytes = R"({"formatVersion":1,"goals":[{"title":"Legacy","deadline":"2020-01-01"}]})";
        QCOMPARE(file.write(bytes), bytes.size());
        file.close();

        QList<StoredGoal> output;
        const IoResult result = ProjectIO::importJson(file.fileName(), &output);
        QVERIFY2(result.ok, qPrintable(result.error));
        QCOMPARE(output.size(), 1);
        QVERIFY(output.front().steps.isEmpty());
        QCOMPARE(output.front().deadline, QDate(2020, 1, 1));
    }

    void sqlitePersistenceAndRollback() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("isolated.db"));
        QString error;
        {
            GoalDatabase db(QStringLiteral("test-sqlite-first"), path);
            QVERIFY2(db.open(&error), qPrintable(error));
            QVERIFY2(db.ensureSchema(&error), qPrintable(error));
            QVERIFY2(db.insertGoal(sample("original"), &error), qPrintable(error));
            QVERIFY2(db.insertGoal(sample("occupied"), &error), qPrintable(error));
            const auto before = db.allGoals(&error);
            QCOMPARE(before.size(), 2);
            const auto verifyUnchanged = [&] {
                QString readError;
                const auto unchanged = db.allGoals(&readError);
                QVERIFY2(readError.isEmpty(), qPrintable(readError));
                QCOMPARE(unchanged.size(), before.size());
                for (qsizetype i = 0; i < before.size(); ++i) {
                    QCOMPARE(unchanged[i].title, before[i].title);
                    QCOMPARE(unchanged[i].deadline, before[i].deadline);
                    QCOMPARE(unchanged[i].steps, before[i].steps);
                }
            };

            QVERIFY(!db.bulkInsert({sample("new"), sample("occupied")}, &error));
            QVERIFY(!error.isEmpty());
            verifyUnchanged();
            error.clear();
            QVERIFY(!db.replaceAll({sample("duplicate"), sample("duplicate")}, &error));
            QVERIFY(!error.isEmpty());
            verifyUnchanged();
            error.clear();
            QVERIFY(!db.updateGoal("original", "occupied", QDate(2030, 3, 5), &error));
            QVERIFY(error.contains(QStringLiteral("уже существует")));
            error.clear();
            QVERIFY(!db.updateGoal("missing", "new", QDate(2030, 3, 5), &error));
            QVERIFY(!error.isEmpty());
            error.clear();
            verifyUnchanged();
            QVERIFY2(db.updateGoal("original", "renamed", QDate(2030, 3, 5), &error), qPrintable(error));
        }
        {
            GoalDatabase reopened(QStringLiteral("test-sqlite-reopen"), path);
            QVERIFY2(reopened.open(&error), qPrintable(error));
            QCOMPARE(reopened.path(), path);
            const auto rows = reopened.allGoals(&error);
            QCOMPARE(rows.size(), 2);
            const auto renamed = std::find_if(rows.cbegin(), rows.cend(),
                                              [](const StoredGoal &goal) { return goal.title == "renamed"; });
            QVERIFY(renamed != rows.cend());
            QCOMPARE(renamed->deadline, QDate(2030, 3, 5));
            QCOMPARE(renamed->steps, sample().steps);
            QVERIFY2(reopened.removeGoal(QStringLiteral("renamed"), &error), qPrintable(error));
            QCOMPARE(reopened.goalCount(), 1);
        }
    }
};

QTEST_GUILESS_MAIN(CoreTests)
#include "core_tests.moc"
