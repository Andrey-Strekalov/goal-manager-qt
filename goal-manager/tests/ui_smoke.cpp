#include <QUuid>
#include <QApplication>
#include <QDialog>
#include <QAction>
#include <QInputDialog>
#include <QDir>
#include <QFile>
#include <QLineEdit>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>
#include <QTreeView>
#include <QtTest>

#include "core/goaldatabase.h"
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
            const auto firstStep = tree->model()->index(0, 0, goal);
            auto *deleteButton = window.findChild<QPushButton *>(QStringLiteral("btnDelete"));
            QVERIFY(deleteButton);
            tree->setCurrentIndex(firstStep);
            QVERIFY(!deleteButton->isEnabled());
            tree->setCurrentIndex(goal);
            QVERIFY(deleteButton->isEnabled());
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
};

QTEST_MAIN(UiSmoke)
#include "ui_smoke.moc"
