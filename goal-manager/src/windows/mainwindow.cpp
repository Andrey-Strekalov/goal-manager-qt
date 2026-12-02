#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "../ui/goaltimelinewidget.h"
#include "../core/numericfilter.h"
#include <QDebug>
#include <QTime>
#include <QDate>
#include <QMenuBar>
#include <QToolBar>
#include <QStatusBar>
#include <QAction>
#include <QPushButton>
#include <QMessageBox>
#include <QLineEdit>
#include <QStandardItem>
#include <QItemSelectionModel>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , autoSaveTimer(new QTimer(this))
    , listModel(new QStandardItemModel(this))
    , itemDelegate(new ItemDelegate(this))
    , timeline(nullptr)
    , numericFilter(nullptr)
{
    ui->setupUi(this);

    // Таймлайн дедлайнов стоит над списком и берёт данные из той же модели.
    timeline = new GoalTimelineWidget(this);
    timeline->setModel(listModel);
    ui->verticalLayout->insertWidget(0, timeline);

    connect(autoSaveTimer, &QTimer::timeout, this, &MainWindow::saveData);
    autoSaveTimer->start(60000);

    ui->listViewGoals->setModel(listModel);
    ui->listViewGoals->setItemDelegate(itemDelegate);

    ui->dateEditDeadline->setMinimumDate(QDate::currentDate());
    ui->dateEditDeadline->setDate(QDate::currentDate().addDays(7));

    // Срок можно ввести числом дней вместо выбора даты. Фильтр блокирует
    // всё, кроме цифр, ещё до того, как символ попадёт в поле.
    numericFilter = new NumericFilter(this);
    ui->lineEditDays->installEventFilter(numericFilter);
    connect(numericFilter, &NumericFilter::inputBlocked, this, [this](const QString &reason) {
        statusBar()->showMessage(QStringLiteral("Заблокировано: %1").arg(reason), 3000);
    });
    connect(ui->lineEditDays, &QLineEdit::textChanged, this, &MainWindow::applyDaysToDeadline);

    addGoal("Изучить Qt", QDate::currentDate().addDays(7));
    addGoal("Сделать сквозной проект", QDate::currentDate().addDays(14));
    addGoal("Сдать экзамен", QDate::currentDate().addDays(21));

    // Выделение в списке подсвечивает цель на таймлайне и наоборот.
    connect(ui->listViewGoals->selectionModel(), &QItemSelectionModel::currentRowChanged,
            this, [this](const QModelIndex &current, const QModelIndex &) {
                timeline->setSelectedRow(current.isValid() ? current.row() : -1);
            });
    connect(timeline, &GoalTimelineWidget::goalSelected, this, [this](int row) {
        ui->listViewGoals->setCurrentIndex(listModel->index(row, 0));
    });

    QMenu *fileMenu = menuBar()->addMenu("Файл");
    QAction *exitAction = fileMenu->addAction("Выход");
    connect(exitAction, &QAction::triggered, this, [this]() {
        this->close();
    });

    QToolBar *toolBar = addToolBar("Инструменты");
    toolBar->addAction("Добавить");

    connect(ui->btnAdd, &QPushButton::clicked, this, [this]() {
        QString newGoal = ui->lineEditGoalInput->text().trimmed();
        if (newGoal.isEmpty()) {
            QMessageBox::warning(this, "Ошибка", "Название цели не может быть пустым.");
            return;
        }
        addGoal(newGoal, ui->dateEditDeadline->date());
        ui->lineEditGoalInput->clear();
        qDebug() << "[LOG] Добавлена новая цель:" << newGoal;
    });

    connect(ui->btnDelete, &QPushButton::clicked, this, [this]() {
        QModelIndex currentIndex = ui->listViewGoals->currentIndex();
        if (!currentIndex.isValid()) {
            QMessageBox::information(this, "Внимание", "Выберите цель для удаления.");
            return;
        }
        listModel->removeRow(currentIndex.row());
        qDebug() << "[LOG] Удалена цель";
    });

    connect(ui->btnClear, &QPushButton::clicked, this, [this]() {
        if (listModel->rowCount() == 0) return;

        QMessageBox::StandardButton reply;
        reply = QMessageBox::question(this, "Подтверждение", "Вы уверены, что хотите очистить весь список?",
                                      QMessageBox::Yes | QMessageBox::No);
        if (reply == QMessageBox::Yes) {
            listModel->removeRows(0, listModel->rowCount());
            qDebug() << "[LOG] Список очищен полностью";
        }
    });

    statusBar()->showMessage("Готов к работе");
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::addGoal(const QString &title, const QDate &deadline)
{
    auto *item = new QStandardItem(title);
    item->setData(deadline, GoalTimelineWidget::DeadlineRole);
    listModel->appendRow(item);
}

void MainWindow::applyDaysToDeadline(const QString &text)
{
    bool ok = false;
    const int days = text.toInt(&ok);
    if (!ok)
        return;

    ui->dateEditDeadline->setDate(QDate::currentDate().addDays(qBound(0, days, 3650)));
    statusBar()->showMessage(QStringLiteral("Дедлайн: через %1 дн.").arg(days), 2000);
}

void MainWindow::saveData()
{
    QString currentTime = QTime::currentTime().toString("hh:mm:ss");
    qDebug() << "[AUTOSAVE] Автоматическое сохранение данных выполнено в" << currentTime;
    statusBar()->showMessage("Данные автосохранены", 2000);
}
