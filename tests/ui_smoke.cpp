#include <QUuid>
#include <QApplication>
#include <QComboBox>
#include <QDateEdit>
#include <QDialog>
#include <QAction>
#include <QInputDialog>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QProgressBar>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QMenu>
#include <QProcess>
#include <QSignalBlocker>
#include <QUdpSocket>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTemporaryDir>
#include <QTimer>
#include <QToolButton>
#include <QTreeView>
#include <QTableView>
#include <QTableWidget>
#include <QSqlTableModel>
#include <QSortFilterProxyModel>
#include <QJsonArray>
#include <QJsonDocument>
#include <QtTest>

#include "storage/goaldatabase.h"
#include "api/holidayclient.h"
#include "widgets/goaltimelinewidget.h"
#include "network/udpsync.h"
#include "ui/theme.h"
#include "windows/mainwindow.h"

namespace {

// Удаляет изолированный профиль теста после уничтожения окон и SQL-подключений.
struct ProfileCleanup {
    QDir directory;
    ~ProfileCleanup() { directory.removeRecursively(); }
};

void compareGoals(const QList<StoredGoal> &actual, const QList<StoredGoal> &expected)
{
    QCOMPARE(actual.size(), expected.size());
    for (qsizetype i = 0; i < expected.size(); ++i) {
        QCOMPARE(actual[i].title, expected[i].title);
        QCOMPARE(actual[i].deadline, expected[i].deadline);
        QCOMPARE(actual[i].steps, expected[i].steps);
    }
}

void clickHeader(QHeaderView *header, int column)
{
    const int x = header->sectionViewportPosition(column) + header->sectionSize(column) / 2;
    QTest::mouseClick(header->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(x, header->height() / 2));
}

// Режим дочернего процесса открывает тот же профиль и проверяет восстановленное дерево.
bool checkReopenedProfile(const QStringList &arguments)
{
#ifndef Q_OS_LINUX
    QStandardPaths::setTestModeEnabled(true);
#endif
    qApp->setApplicationName(arguments.at(2));
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, arguments.at(3));
    MainWindow reopened;
    auto *tree = reopened.findChild<QTreeView *>("listViewGoals");
    auto *search = reopened.findChild<QLineEdit *>("goalSearch");
    if (!tree || !search)
        return false;
    const auto model = tree->model();
    const auto date = QDate::fromString(arguments.at(6), Qt::ISODate);
    search->setText(arguments.at(4));
    const auto goal = model->index(0, 0);
    if (model->rowCount() != 1 || goal.data().toString() != arguments.at(4)
        || goal.data(Qt::UserRole + 1).toDate() != date
        || model->index(0, 2).data().toString() != QStringLiteral("50%")
        || model->rowCount(goal) != 2
        || model->index(0, 0, goal).data(Qt::CheckStateRole).toInt() != Qt::Checked
        || model->index(1, 0, goal).data(Qt::CheckStateRole).toInt() != Qt::Unchecked)
        return false;
    search->setText(arguments.at(5));
    return model->rowCount() == 1 && model->index(0, 0).data(Qt::UserRole + 1).toDate() == date;
}

}

// Проверяет пользовательские сценарии через виджеты и реальные подключения SQLite.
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
        const ProfileCleanup cleanup{data};
        qApp->setStyle("Fusion");
        qApp->setPalette(appPalette(false));
        qApp->setStyleSheet(appStyleSheet());
        const QString title = QStringLiteral("Подготовить демонстрацию");
        const QString renamed = QStringLiteral("Подготовить и защитить демонстрацию");
        const QString editedTitle = QStringLiteral("Edited title");
        const auto editedDeadline = QDate::currentDate().addDays(30);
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
            auto *sort = qobject_cast<QSortFilterProxyModel *>(database->model());
            QVERIFY(sort);
            auto *sql = qobject_cast<QSqlTableModel *>(sort->sourceModel());
            QVERIFY(sql);
            GoalDatabase check(QStringLiteral("verify-table"));
            QString error;
            QVERIFY2(check.open(&error), qPrintable(error));
            const auto prior = check.allGoals(&error);
            QVERIFY2(error.isEmpty(), qPrintable(error));
            QVERIFY(prior.size() > 2);

            QToolButton *databasePage = nullptr;
            for (auto *button : window.findChildren<QToolButton *>())
                if (button->text() == QStringLiteral("База данных"))
                    databasePage = button;
            QVERIFY(databasePage);
            databasePage->click();
            QTRY_VERIFY(database->isVisible());
            const auto deadlineIndex = sql->index(0, sql->fieldIndex("deadline"));
            QVERIFY(deadlineIndex.isValid());
            const auto original = deadlineIndex.data(Qt::EditRole);
            for (const QString &invalid : {QStringLiteral("21.12."), QStringLiteral("30.02.2026")}) {
                window.statusBar()->clearMessage();
                const auto cell = sort->mapFromSource(deadlineIndex);
                database->setCurrentIndex(cell);
                database->edit(cell);
                auto *editor = database->findChild<QDateEdit *>();
                QVERIFY(editor);
                auto *input = editor->findChild<QLineEdit *>();
                QVERIFY(input);
                {
                    // Доставляем сырой текст в путь завершения правки до автокоррекции календаря.
                    const QSignalBlocker beforeAutocorrection(input);
                    input->setText(invalid);
                }
                QCOMPARE(input->text(), invalid);
                QTest::keyClick(editor, Qt::Key_Return);
                QVERIFY2(window.statusBar()->currentMessage().contains(QStringLiteral("действительную дату")),
                         qPrintable(window.statusBar()->currentMessage()));
                QTRY_VERIFY(!database->findChild<QDateEdit *>());
                QCOMPARE(deadlineIndex.data(Qt::EditRole), original);
            }
            QVERIFY(!sql->setData(deadlineIndex, "21-12-"));
            QVERIFY(window.statusBar()->currentMessage().contains(QStringLiteral("действительную дату")));
            QVERIFY(!sql->setData(deadlineIndex, "2026-02-30"));
            QVERIFY(window.statusBar()->currentMessage().contains(QStringLiteral("действительную дату")));
            QCOMPARE(deadlineIndex.data(Qt::EditRole), original);
            const auto titleIndex = sql->index(0, sql->fieldIndex("title"));
            const auto oldTitle = titleIndex.data(Qt::EditRole);
            QVERIFY(!sql->setData(titleIndex, QString()));
            QVERIFY(window.statusBar()->currentMessage().contains(QStringLiteral("не может быть пустым")));
            QVERIFY(!sql->setData(titleIndex, "   "));
            QCOMPARE(titleIndex.data(Qt::EditRole), oldTitle);
            compareGoals(check.allGoals(&error), prior);

            // Первая строка успевает записаться до конфликта во второй. Откат должен восстановить обе.
            QVERIFY(sql->setData(deadlineIndex, editedDeadline.toString(Qt::ISODate)));
            QVERIFY(sql->setData(sql->index(1, titleIndex.column()), oldTitle));
            QString warning;
            QTimer answerWarning;
            connect(&answerWarning, &QTimer::timeout, &window, [&] {
                if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                    warning = box->text();
                    box->accept();
                }
            });
            answerWarning.start(5);
            QVERIFY(QMetaObject::invokeMethod(&window, "submitDatabaseChanges"));
            answerWarning.stop();
            QVERIFY(warning.contains(QStringLiteral("уже существует")));
            compareGoals(check.allGoals(&error), prior);
            QCOMPARE(sql->index(0, deadlineIndex.column()).data(Qt::EditRole), original);

            const int titleColumn = sql->fieldIndex("title");
            const int deadlineColumn = sql->fieldIndex("deadline");
            const auto pendingTitle = sql->index(0, titleColumn);
            const auto deadlineCell = sort->mapFromSource(sql->index(0, deadlineColumn));
            database->setCurrentIndex(deadlineCell);
            database->edit(deadlineCell);
            auto *dateEditor = database->findChild<QDateEdit *>();
            QVERIFY(dateEditor);
            dateEditor->setDate(editedDeadline);
            QTest::keyClick(dateEditor, Qt::Key_Return);
            QTRY_COMPARE(sql->index(0, deadlineColumn).data(Qt::EditRole).toString(),
                         editedDeadline.toString(Qt::ISODate));
            QVERIFY(sql->setData(pendingTitle, editedTitle));
            const auto oldOrder = database->horizontalHeader()->sortIndicatorOrder();
            clickHeader(database->horizontalHeader(), titleColumn);
            QVERIFY(database->horizontalHeader()->sortIndicatorOrder() != oldOrder);
            QCOMPARE(sort->mapFromSource(pendingTitle).data().toString(), editedTitle);
            QVERIFY(sql->isDirty(pendingTitle));
            compareGoals(check.allGoals(&error), prior);
            QVERIFY(QMetaObject::invokeMethod(&window, "submitDatabaseChanges"));
            const auto saved = check.allGoals(&error);
            QCOMPARE(saved.size(), prior.size());
            const auto edited = std::find_if(saved.cbegin(), saved.cend(),
                [&](const StoredGoal &goal) { return goal.title == editedTitle; });
            QVERIFY(edited != saved.cend());
            QCOMPARE(edited->deadline, editedDeadline);

            clickHeader(database->horizontalHeader(), titleColumn);
            QModelIndex toRemove;
            for (int row = 0; row < sort->rowCount(); ++row) {
                const auto index = sort->index(row, titleColumn);
                if (sort->mapToSource(index).row() != row && index.data().toString() != editedTitle) {
                    toRemove = index;
                    break;
                }
            }
            QVERIFY(toRemove.isValid());
            const auto removedTitle = toRemove.data().toString();
            database->selectRow(toRemove.row());
            QTimer confirmDelete;
            connect(&confirmDelete, &QTimer::timeout, &window, [] {
                if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
                    box->button(QMessageBox::Yes)->click();
            });
            confirmDelete.start(5);
            QVERIFY(QMetaObject::invokeMethod(&window, "removeDatabaseRows"));
            confirmDelete.stop();
            auto expected = saved;
            expected.removeIf([&](const StoredGoal &goal) { return goal.title == removedTitle; });
            QCOMPARE(expected.size(), saved.size() - 1);
            compareGoals(check.allGoals(&error), expected);
            auto *closePanel = window.findChild<QPushButton *>("panelClose");
            QVERIFY(closePanel);
            closePanel->click();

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
            bool blankExplained = false;
            QTimer::singleShot(0, &window, [&] {
                auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                if (dialog) {
                    const auto edits = dialog->findChildren<QLineEdit *>();
                    for (auto *edit : edits) {
                        if (edit->placeholderText() == QStringLiteral("Название цели")) {
                            if (auto *ok = dialog->findChild<QPushButton *>(QStringLiteral("primaryAction"))) {
                                auto *reason = dialog->findChild<QLabel *>("goalTitleError");
                                blankExplained = reason && reason->isVisible() && !ok->isEnabled()
                                    && reason->text().contains(QStringLiteral("не может быть пустым"));
                                edit->setText("   ");
                                blankExplained &= reason && reason->isVisible() && !ok->isEnabled();
                                edit->setText(title);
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
            QVERIFY(blankExplained);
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
            auto *status = window.findChild<QComboBox *>("statusFilter");
            QVERIFY(status);
            status->setCurrentIndex(3);
            QCOMPARE(tree->model()->rowCount(), 0);
            status->setCurrentIndex(1);
            QCOMPARE(tree->model()->rowCount(), 1);
            clickHeader(tree->header(), 2);
            QCOMPARE(tree->model()->index(0, 0).data().toString(), title);
            QCOMPARE(tree->model()->rowCount(tree->model()->index(0, 0)), 2);
            status->setCurrentIndex(0);
            search->clear();
            for (const int column : {0, 1, 2}) {
                for (int click = 0; click < 2; ++click) {
                    if (click)
                        QVERIFY(tree->header()->sortIndicatorSection() == column);
                    const auto previousOrder = tree->header()->sortIndicatorOrder();
                    clickHeader(tree->header(), column);
                    QCOMPARE(tree->header()->sortIndicatorSection(), column);
                    const auto order = tree->header()->sortIndicatorOrder();
                    if (click)
                        QVERIFY(order != previousOrder);
                    for (int row = 1; row < tree->model()->rowCount(); ++row) {
                        auto left = tree->model()->index(row - 1, column);
                        auto right = tree->model()->index(row, column);
                        if (order == Qt::DescendingOrder)
                            std::swap(left, right);
                        if (column == 1)
                            QVERIFY(left.data(Qt::UserRole + 1).toDate() <= right.data(Qt::UserRole + 1).toDate());
                        else if (column == 2)
                            QVERIFY(left.data(Qt::UserRole).toInt() <= right.data(Qt::UserRole).toInt());
                        else
                            QVERIFY(left.data().toString() <= right.data().toString());
                    }
                    for (int row = 0; row < tree->model()->rowCount(); ++row) {
                        const auto parent = tree->model()->index(row, 0);
                        if (parent.data().toString() == title) {
                            QCOMPARE(tree->model()->rowCount(parent), 2);
                            QCOMPARE(tree->model()->index(0, 0, parent).data().toString(),
                                     QStringLiteral("Подготовить данные"));
                            QCOMPARE(tree->model()->index(1, 0, parent).data().toString(),
                                     QStringLiteral("Показать результат"));
                        } else {
                            QCOMPARE(tree->model()->rowCount(parent), 0);
                        }
                    }
                }
            }
            search->setText(title);
            QCOMPARE(tree->model()->rowCount(), 1);
            const auto priorEdit = check.allGoals(&error);
            for (const QString &newTitle : {editedTitle, renamed}) {
                bool foundAction = false;
                bool editedForm = false;
                warning.clear();
                answerWarning.start(5);
                QTimer::singleShot(0, &window, [&] {
                    auto *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
                    if (!menu) {
                        QTest::keyClick(tree, Qt::Key_Escape);
                        return;
                    }
                    for (auto *action : menu->actions()) {
                        if (action->text() != QStringLiteral("Редактировать цель"))
                            continue;
                        foundAction = true;
                        QTimer::singleShot(0, &window, [&] {
                            if (auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget())) {
                                auto *edit = dialog->findChild<QLineEdit *>();
                                auto *date = dialog->findChild<QDateEdit *>();
                                auto *save = dialog->findChild<QPushButton *>("primaryAction");
                                if (edit && date && save) {
                                    edit->setText(newTitle);
                                    date->setDate(editedDeadline);
                                    editedForm = save->isEnabled();
                                    save->click();
                                }
                                if (!editedForm)
                                    dialog->reject();
                            }
                        });
                        QTest::mouseClick(menu, Qt::LeftButton, Qt::NoModifier,
                                          menu->actionGeometry(action).center());
                        return;
                    }
                    menu->close();
                });
                const auto point = tree->visualRect(tree->model()->index(0, 0)).center();
                emit tree->customContextMenuRequested(point);
                answerWarning.stop();
                QVERIFY(foundAction && editedForm);
                if (newTitle == editedTitle) {
                    QVERIFY(warning.contains(QStringLiteral("уже существует")));
                    compareGoals(check.allGoals(&error), priorEdit);
                }
            }
            QTest::qWait(400);
            const QString screenshot = qEnvironmentVariable("GOAL_MANAGER_SMOKE_SCREENSHOT");
            if (!screenshot.isEmpty())
                QVERIFY(window.grab().save(screenshot));
            window.close();
            QTRY_VERIFY(!window.isVisible());
        }
        {
            QProcess reopened;
            reopened.setProcessChannelMode(QProcess::MergedChannels);
            reopened.start(QCoreApplication::applicationFilePath(),
                           {QStringLiteral("--verify-reopened"), app, settings.path(),
                            renamed, editedTitle, editedDeadline.toString(Qt::ISODate)});
            QVERIFY2(reopened.waitForFinished(10000), qPrintable(reopened.errorString()));
            QCOMPARE(reopened.exitStatus(), QProcess::NormalExit);
            QVERIFY2(reopened.exitCode() == 0, reopened.readAll().constData());
        }
        {
            MainWindow window;
            window.show();
            const auto path = appData.filePath("large-import.txt");
            QFile fixture(path);
            QVERIFY(fixture.open(QIODevice::WriteOnly));
            constexpr int GOAL_COUNT = 12000;
            const auto date = QDate::currentDate().addDays(30).toString(Qt::ISODate).toUtf8();
            for (int i = 0; i < GOAL_COUNT; ++i)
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
            QTRY_COMPARE_WITH_TIMEOUT(table->model()->rowCount(), initialRows + GOAL_COUNT, 15000);
            QVERIFY(sawWritePhase);
            GoalDatabase check(QStringLiteral("verify-exchange"));
            QString error;
            QVERIFY2(check.open(&error), qPrintable(error));
            const auto before = check.allGoals(&error);
            QVERIFY(error.isEmpty());
            QVERIFY(before.size() >= GOAL_COUNT);
            QTimer answer;
            bool declineReplacement = false;
            bool sawConfirmation = false;
            QString exchangeError;
            connect(&answer, &QTimer::timeout, &window, [&] {
                if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                    if (auto *button = box->button(declineReplacement ? QMessageBox::No : QMessageBox::Yes)) {
                        sawConfirmation = true;
                        button->click();
                    } else {
                        exchangeError = box->text();
                        box->accept();
                    }
                }
            });
            answer.start(5);
            for (const bool json : {true, false}) {
                const auto file = appData.filePath(json ? "exchange.json" : "exchange.xml");
                for (const bool importing : {false, true}) {
                    if (importing) {
                        QVERIFY(QFileInfo(file).size() > 0);
                        QVERIFY2(check.removeGoal(before.first().title, &error), qPrintable(error));
                        QCOMPARE(check.goalCount(), before.size() - 1);
                        const auto changed = check.allGoals(&error);
                        declineReplacement = true;
                        sawConfirmation = false;
                        QVERIFY(QMetaObject::invokeMethod(&window, "exchangeProject", Qt::DirectConnection,
                                    Q_ARG(QString, file), Q_ARG(bool, json), Q_ARG(bool, true)));
                        QTRY_VERIFY_WITH_TIMEOUT(window.isEnabled() && !QApplication::activeModalWidget(), 15000);
                        QVERIFY(sawConfirmation);
                        compareGoals(check.allGoals(&error), changed);
                        declineReplacement = false;
                    }
                    sawConfirmation = false;
                    exchangeError.clear();
                    int ticks = 0;
                    QTimer pulse;
                    connect(&pulse, &QTimer::timeout, &window, [&] {
                        if (!window.isEnabled())
                            ++ticks;
                    });
                    pulse.start(1);
                    QVERIFY(QMetaObject::invokeMethod(&window, "exchangeProject", Qt::DirectConnection,
                                Q_ARG(QString, file), Q_ARG(bool, json), Q_ARG(bool, importing)));
                    QVERIFY(!window.isEnabled());
                    QVERIFY(!window.close());
                    QTRY_VERIFY_WITH_TIMEOUT(window.isEnabled() && !QApplication::activeModalWidget(), 15000);
                    QVERIFY(ticks > 0);
                    QCOMPARE(sawConfirmation, importing);
                    QVERIFY2(exchangeError.isEmpty(), qPrintable(exchangeError));
                }
                compareGoals(check.allGoals(&error), before);
                QVERIFY(error.isEmpty());
                qInfo() << (json ? "JSON" : "XML") << "round trip and refusal verified for" << before.size() << "goals";
                QFile corrupt(file);
                QVERIFY(corrupt.open(QIODevice::WriteOnly | QIODevice::Truncate));
                corrupt.write("broken");
                corrupt.close();
                exchangeError.clear();
                QVERIFY(QMetaObject::invokeMethod(&window, "exchangeProject", Qt::DirectConnection,
                            Q_ARG(QString, file), Q_ARG(bool, json), Q_ARG(bool, true)));
                QTRY_VERIFY(window.isEnabled() && !QApplication::activeModalWidget());
                QVERIFY(!exchangeError.isEmpty());
                compareGoals(check.allGoals(&error), before);
                QVERIFY(error.isEmpty());
            }
            QVERIFY(window.isEnabled());
            window.close();
            QTRY_VERIFY(!window.isVisible());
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
        const ProfileCleanup cleanup{data};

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
            QVERIFY(disconnect(sync, &UdpSync::errorOccurred, &window, nullptr));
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

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    const auto arguments = app.arguments();
    if (arguments.size() == 7 && arguments.at(1) == QStringLiteral("--verify-reopened"))
        return checkReopenedProfile(arguments) ? 0 : 1;
    UiSmoke test;
    return QTest::qExec(&test, argc, argv);
}
#include "ui_smoke.moc"
