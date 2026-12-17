#include <QUuid>
#include <QApplication>
#include <QDialog>
#include <QAction>
#include <QInputDialog>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QProgressBar>
#include <QLineEdit>
#include <QMessageBox>
#include <QSignalBlocker>
#include <QUdpSocket>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>
#include <QTreeView>
#include <QTableView>
#include <QTableWidget>
#include <QSqlTableModel>
#include <QJsonArray>
#include <QJsonDocument>
#include <QtTest>

#include "storage/goaldatabase.h"
#include "api/holidayclient.h"
#include "widgets/goaltimelinewidget.h"
#include "network/udpsync.h"
#include "ui/theme.h"
#include "windows/mainwindow.h"

class UiSmoke : public QObject {
    Q_OBJECT

private slots:
    void createSearchAndReopen() {
        // Use a unique app-data directory rather than the user's goals.
        QTemporaryDir appData;
        QVERIFY(appData.isValid());
#ifdef Q_OS_LINUX
        qputenv("XDG_DATA_HOME", appData.path().toUtf8());
#else
        QStandardPaths::setTestModeEnabled(true);
#endif
        const QString app = QStringLiteral("goal-manager-ui-smoke-")
                            + QUuid::createUuid().toString(QUuid::WithoutBraces);
        qApp->setApplicationName(app);
        QTemporaryDir settings;
        QVERIFY(settings.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settings.path());
        QDir data(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
        struct Cleanup { QDir directory; ~Cleanup() { directory.removeRecursively(); } } cleanup{data};
        qApp->setStyle("Fusion");
        qApp->setPalette(appPalette(false));
        qApp->setStyleSheet(appStyleSheet());
        const QString title = QStringLiteral("Подготовить демонстрацию");
        {
            MainWindow window;
            window.resize(1200, 760);
            window.show();
            QTRY_VERIFY(window.findChild<QWidget *>("startupWelcome"));
            auto *welcome = window.findChild<QWidget *>("startupWelcome");
            QCOMPARE(welcome->parentWidget(), static_cast<QWidget *>(&window));
            QCOMPARE(welcome->geometry(), window.rect());
            window.resize(window.width() + 40, window.height() + 30);
            QCOMPARE(welcome->geometry(), window.rect());
            QTest::qWait(1000);
            QVERIFY(window.findChild<QWidget *>("startupWelcome"));
            QTRY_VERIFY(!window.findChild<QWidget *>("startupWelcome"));

            auto *database = window.findChild<QTableView *>("databaseGoals");
            QVERIFY(database);
            auto *sql = qobject_cast<QSqlTableModel *>(database->model());
            QVERIFY(sql);
            const auto deadlineIndex = sql->index(0, sql->fieldIndex("deadline"));
            QVERIFY(deadlineIndex.isValid());
            const auto original = deadlineIndex.data(Qt::EditRole);
            QVERIFY(!sql->setData(deadlineIndex, "21-12-"));
            QVERIFY(!sql->setData(deadlineIndex, "2026-02-30"));
            QCOMPARE(deadlineIndex.data(Qt::EditRole), original);
            QVERIFY(sql->setData(deadlineIndex, QDate::currentDate().addDays(30).toString(Qt::ISODate)));
            sql->revertAll();

            const auto today = QDate::currentDate();
            QCOMPARE(GoalTimelineWidget::colorForDeadline(today.addDays(-1), today), QColor("#C53536"));
            QCOMPARE(GoalTimelineWidget::colorForDeadline(today.addDays(1), today), QColor("#C53536"));
            QCOMPARE(GoalTimelineWidget::colorForDeadline(today.addDays(2), today), QColor("#EDBA30"));
            QCOMPARE(GoalTimelineWidget::colorForDeadline(today.addDays(3), today), QColor("#EDBA30"));
            QCOMPARE(GoalTimelineWidget::colorForDeadline(today.addDays(4), today), QColor("#258450"));

            QJsonArray calendar;
            for (int days = 8; days >= -1; --days) {
                calendar.append(QJsonObject{{"date", today.addDays(days).toString(Qt::ISODate)},
                                            {"localName", QStringLiteral("Праздник %1").arg(days)}});
            }
            calendar.append(calendar.first());
            QFile cache(HolidayClient::cachePath());
            QVERIFY(cache.open(QIODevice::WriteOnly));
            cache.write(QJsonDocument(calendar).toJson());
            cache.close();
            QVERIFY(QMetaObject::invokeMethod(&window, "refreshHolidays"));
            auto *holidays = window.findChild<QTableWidget *>("holidayCalendar");
            QVERIFY(holidays);
            QCOMPARE(holidays->rowCount(), 9);
            QCOMPARE(holidays->item(0, 1)->text(), QStringLiteral("Праздник 0"));
            QCOMPARE(holidays->item(8, 1)->text(), QStringLiteral("Праздник 8"));

            QVERIFY(QMetaObject::invokeMethod(&window, "showAbout"));
            auto *about = window.findChild<QDialog *>("aboutDialog");
            QVERIFY(about && about->isVisible());
            about->close();
            QTRY_VERIFY(!window.findChild<QDialog *>("aboutDialog"));
            auto *tree = window.findChild<QTreeView *>(QStringLiteral("listViewGoals"));
            auto *search = window.findChild<QLineEdit *>(QStringLiteral("goalSearch"));
            QVERIFY(tree);
            QVERIFY(search);
            QVERIFY(tree->model()->rowCount() > 0);

            bool submitted = false;
            QTimer::singleShot(0, &window, [&] {
                auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                if (dialog) {
                    const auto edits = dialog->findChildren<QLineEdit *>();
                    for (auto *edit : edits) {
                        if (edit->placeholderText() == QStringLiteral("Название цели")) {
                            edit->setText(title);
                            if (auto *ok = dialog->findChild<QPushButton *>(QStringLiteral("primaryAction"))) {
                                submitted = ok->isEnabled();
                                ok->click();
                            }
                            break;
                        }
                    }
                    if (!submitted)
                        dialog->reject();
                }
            });
            QVERIFY(QMetaObject::invokeMethod(&window, "newGoalEntry", Qt::DirectConnection));
            QVERIFY(submitted);
            search->setText(title);
            QTRY_COMPARE(tree->model()->rowCount(), 1);
            QCOMPARE(tree->model()->index(0, 0).data().toString(), title);
            const auto goal = tree->model()->index(0, 0);
            tree->setCurrentIndex(goal);
            QAction *addStep = nullptr;
            for (auto *action : window.actions())
                if (action->text() == QStringLiteral("Добавить шаг"))
                    addStep = action;
            QVERIFY(addStep && addStep->isEnabled());
            for (const auto &titleStep : {QStringLiteral("Подготовить данные"), QStringLiteral("Показать результат")}) {
                QTimer::singleShot(0, &window, [&] {
                    if (auto *dialog = qobject_cast<QInputDialog *>(QApplication::activeModalWidget())) {
                        dialog->setTextValue(titleStep);
                        dialog->accept();
                    }
                });
                addStep->trigger();
            }
            QCOMPARE(tree->model()->rowCount(goal), 2);
            QTRY_VERIFY(tree->isExpanded(goal));
            const auto firstStep = tree->model()->index(0, 0, goal);
            auto *remove = window.findChild<QPushButton *>("btnDelete");
            tree->setCurrentIndex(firstStep);
            QVERIFY(remove && !remove->isEnabled());
            QVERIFY(tree->model()->setData(firstStep, Qt::Checked, Qt::CheckStateRole));
            QCOMPARE(tree->model()->index(0, 2).data().toString(), QStringLiteral("50%"));
            search->clear();
            QTest::qWait(400);
            const QString screenshot = qEnvironmentVariable("GOAL_MANAGER_SMOKE_SCREENSHOT");
            if (!screenshot.isEmpty())
                QVERIFY(window.grab().save(screenshot));
            window.close();
            QTRY_VERIFY(!window.isVisible());
        }
        {
            MainWindow reopened;
            auto *tree = reopened.findChild<QTreeView *>(QStringLiteral("listViewGoals"));
            auto *search = reopened.findChild<QLineEdit *>(QStringLiteral("goalSearch"));
            QVERIFY(tree);
            QVERIFY(search);
            search->setText(title);
            QTRY_COMPARE(tree->model()->rowCount(), 1);
            QCOMPARE(tree->model()->index(0, 0).data().toString(), title);
            QCOMPARE(tree->model()->index(0, 2).data().toString(), QStringLiteral("50%"));
        }
        {
            MainWindow window;
            window.show();
            const auto path = appData.filePath("large-import.txt");
            QFile fixture(path);
            QVERIFY(fixture.open(QIODevice::WriteOnly));
            constexpr int count = 12000;
            const auto date = QDate::currentDate().addDays(30).toString(Qt::ISODate).toUtf8();
            for (int i = 0; i < count; ++i)
                QVERIFY(fixture.write("Imported " + QByteArray::number(i) + ";" + date + "\n") > 0);
            fixture.close();

            auto *table = window.findChild<QTreeView *>("listViewGoals");
            auto *bar = window.findChild<QProgressBar *>();
            QVERIFY(table && bar);
            const int initialRows = table->model()->rowCount();
            bool sawWritePhase = false;
            QTimer heartbeat;
            heartbeat.setInterval(0);
            connect(&heartbeat, &QTimer::timeout, &window, [&] {
                if (bar->isVisible() && bar->maximum() == 0) {
                    sawWritePhase = true;
                    heartbeat.stop();
                }
            });
            heartbeat.start();
            QTimer::singleShot(0, &window, [&] {
                auto *dialog = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
                if (dialog) {
                    dialog->selectFile(path);
                    QMetaObject::invokeMethod(dialog, "accept", Qt::DirectConnection);
                }
            });
            QVERIFY(QMetaObject::invokeMethod(&window, "importGoals", Qt::DirectConnection));
            QTRY_COMPARE_WITH_TIMEOUT(table->model()->rowCount(), initialRows + count, 15000);
            QVERIFY(sawWritePhase);
            QVERIFY(window.isEnabled());
        }
        {
            GoalDatabase db(QStringLiteral("smoke-clear"));
            QString error;
            QVERIFY2(db.open(&error), qPrintable(error));
            QVERIFY2(db.clearGoals(&error), qPrintable(error));
        }
        {
            MainWindow reopenedEmpty;
            auto *tree = reopenedEmpty.findChild<QTreeView *>(QStringLiteral("listViewGoals"));
            QVERIFY(tree);
            QCOMPARE(tree->model()->rowCount(), 0);
        }
    }

    void confirmCloseWithActiveUdp() {
        QTemporaryDir appData;
        QVERIFY(appData.isValid());
#ifdef Q_OS_LINUX
        qputenv("XDG_DATA_HOME", appData.path().toUtf8());
#else
        QStandardPaths::setTestModeEnabled(true);
#endif
        qApp->setApplicationName(QStringLiteral("goal-manager-udp-close-")
                                 + QUuid::createUuid().toString(QUuid::WithoutBraces));
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, appData.path());
        QDir data(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
        struct Cleanup { QDir directory; ~Cleanup() { directory.removeRecursively(); } } cleanup{data};

        const auto start = [](UdpSync *sync, QString *error) {
            QUdpSocket reservation;
            if (!reservation.bind(QHostAddress::AnyIPv4, quint16(0))) {
                *error = reservation.errorString();
                return false;
            }
            const quint16 port = reservation.localPort();
            reservation.close();
            // The test checks shutdown, not broadcast delivery on the CI network.
            const QSignalBlocker ignoreBroadcastAlerts(sync);
            return sync->start(QStringLiteral("Close smoke test"), port, error);
        };

        {
            MainWindow window;
            window.show();
            auto *sync = window.findChild<UdpSync *>();
            QVERIFY(sync);
            // Restricted runners can reject broadcasts while still allowing local UDP sockets.
            disconnect(sync, SIGNAL(errorOccurred(QString)), &window, nullptr);
            QString error;
            QVERIFY2(start(sync, &error), qPrintable(error));
            QVERIFY(!window.close());
            auto *prompt = window.findChild<QMessageBox *>(QStringLiteral("udpExitPrompt"));
            QVERIFY(prompt);
            QTRY_VERIFY(prompt->isVisible());
            QVERIFY(!window.close());
            QCOMPARE(window.findChildren<QMessageBox *>(QStringLiteral("udpExitPrompt")).size(), 1);
            auto *cancel = prompt->findChild<QPushButton *>(QStringLiteral("udpCancelExit"));
            QVERIFY(cancel);
            QCOMPARE(prompt->defaultButton(), cancel);
            QTest::keyClick(prompt, Qt::Key_Escape);
            QTRY_VERIFY(!window.findChild<QMessageBox *>(QStringLiteral("udpExitPrompt")));
            QVERIFY(window.isVisible());
            QVERIFY(sync->isRunning());

            QVERIFY(!window.close());
            prompt = window.findChild<QMessageBox *>(QStringLiteral("udpExitPrompt"));
            QVERIFY(prompt);
            auto *stopAndExit = prompt->findChild<QPushButton *>(QStringLiteral("udpStopAndExit"));
            QVERIFY(stopAndExit);
            stopAndExit->click();
            QVERIFY(!sync->isRunning());
            QTRY_VERIFY(!window.isVisible());
        }

        // Destruction without a close event must also release an active socket safely.
        quint16 priorPort = 0;
        {
            MainWindow window;
            auto *sync = window.findChild<UdpSync *>();
            QVERIFY(sync);
            QUdpSocket reservation;
            QVERIFY(reservation.bind(QHostAddress::AnyIPv4, quint16(0)));
            priorPort = reservation.localPort();
            reservation.close();
            const QSignalBlocker ignoreBroadcastAlerts(sync);
            QString error;
            QVERIFY2(sync->start(QStringLiteral("Destruction smoke test"), priorPort, &error), qPrintable(error));
        }
        QUdpSocket reopened;
        QVERIFY2(reopened.bind(QHostAddress::AnyIPv4, priorPort, QUdpSocket::DontShareAddress),
                 qPrintable(reopened.errorString()));
    }
};

QTEST_MAIN(UiSmoke)
#include "ui_smoke.moc"
