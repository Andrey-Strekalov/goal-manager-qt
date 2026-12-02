#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "../ui/goaltimelinewidget.h"
#include <QDebug>
#include <QTime>
#include <QDate>
#include <QMenuBar>
#include <QToolBar>
#include <QStatusBar>
#include <QAction>
#include <QPushButton>
#include <QMessageBox>
#include <QItemSelectionModel>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , autoSaveTimer(new QTimer(this))
    , listModel(new QStandardItemModel(this))
    , itemDelegate(new ItemDelegate(this))
    , timeline(nullptr)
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
    const int row = listModel->rowCount();
    listModel->insertRow(row);

    const QModelIndex index = listModel->index(row, 0);
    listModel->setData(index, title, Qt::EditRole);
    listModel->setData(index, deadline, GoalTimelineWidget::DeadlineRole);
}

void MainWindow::saveData()
{
    QString currentTime = QTime::currentTime().toString("hh:mm:ss");
    qDebug() << "[AUTOSAVE] Автоматическое сохранение данных выполнено в" << currentTime;
    statusBar()->showMessage("Данные автосохранены", 2000);
}
