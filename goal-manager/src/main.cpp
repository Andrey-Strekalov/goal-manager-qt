#include "windows/mainwindow.h"
#include <QDebug>
#include "core/goalvalidator.h"
#include "core/goalcalculator.h"
#include "core/logger.h"
#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);

    // Журнал ставится до создания окна: тогда в лог попадает всё, включая
    // сообщения конструктора и ошибки подключения к базе.
    if (Logger::install())
        qInfo() << "Журнал открыт:" << Logger::logPath();
    else
        qWarning() << "Не удалось открыть журнал, сообщения идут только в консоль";

    qInfo() << "Приложение запущено, версия Qt" << QT_VERSION_STR;

    MainWindow w;
    w.show();


    // Внутри MainWindow::MainWindow():
    Goal testGoal;
    testGoal.deadline = QDate::currentDate().addDays(10); // Дедлайн через 10 дней
    testGoal.steps = { {1, "Шаг 1", true}, {2, "Шаг 2", false}, {3, "Шаг 3", true} };

    // Тестируем логику
    qDebug() << "Прогресс:" << GoalCalculator::calculateProgress(testGoal) << "%";
    // Выведет 66% (потому что 2 из 3 шагов выполнены)

    qDebug() << "Дней до дедлайна:" << GoalCalculator::daysUntilDeadline(testGoal.deadline);
    // Выведет 10

    auto validation = GoalValidator::validateGoal("", QDate::currentDate().addDays(-5));
    qDebug() << "Валидация (пустое имя и прошлое):" << validation.first << validation.second;
    // Выведет false и "Название цели не может быть пустым."


    const int code = QApplication::exec();
    qInfo() << "Приложение завершено, код" << code;
    Logger::shutdown();
    return code;
}
