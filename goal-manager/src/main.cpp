#include "windows/mainwindow.h"
#include <QDebug>
#include "core/logger.h"
#include "ui/theme.h"
#include <QApplication>
#include <QIcon>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    a.setWindowIcon(QIcon(QStringLiteral(":/app/goal-manager.png")));
    a.setStyle("Fusion");
    a.setPalette(appPalette(false));
    a.setStyleSheet(appStyleSheet());

    // Журнал ставится до создания окна: тогда в лог попадает всё, включая
    // сообщения конструктора и ошибки подключения к базе.
    if (Logger::install())
        qInfo() << "Журнал открыт:" << Logger::logPath();
    else
        qWarning() << "Не удалось открыть журнал, сообщения идут только в консоль";

    qInfo() << "Приложение запущено, версия Qt" << QT_VERSION_STR;

    MainWindow w;
    w.showMaximized();

    const int code = QApplication::exec();
    qInfo() << "Приложение завершено, код" << code;
    Logger::shutdown();
    return code;
}
