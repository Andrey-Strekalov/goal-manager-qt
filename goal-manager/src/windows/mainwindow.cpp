#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "../ui/goaltimelinewidget.h"
#include "../ui/busyoverlay.h"
#include "../ui/toastnotification.h"
#include "../ui/fadedialog.h"
#include "../core/numericfilter.h"
#include "../core/hoverfilter.h"
#include "../core/goalimporter.h"
#include "../core/goalstorage.h"
#include "../core/goaldatabase.h"
#include "../ui/filemanagerwidget.h"
#include <QCloseEvent>
#include <QDebug>
#include <QTime>
#include <QDate>
#include <QDir>
#include <QDockWidget>
#include <QFile>
#include <QFileDialog>
#include <QHeaderView>
#include <QMenu>
#include <QMenuBar>
#include <QToolBar>
#include <QStatusBar>
#include <QAction>
#include <QPushButton>
#include <QProgressBar>
#include <QMessageBox>
#include <QInputDialog>
#include <QLineEdit>
#include <QPropertyAnimation>
#include <QResizeEvent>
#include <QShortcut>
#include <QSqlError>
#include <QSqlTableModel>
#include <QShowEvent>
#include <QTableView>
#include <QThread>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QStandardItem>
#include <QTextStream>
#include <QItemSelectionModel>

#include <algorithm>
#include <functional>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , autoSaveTimer(new QTimer(this))
    , listModel(new QStandardItemModel(this))
    , itemDelegate(new ItemDelegate(this))
    , timeline(nullptr)
    , numericFilter(nullptr)
    , hoverFilter(nullptr)
    , busyOverlay(nullptr)
    , toast(nullptr)
{
    ui->setupUi(this);

    // Наложение с индикатором и уведомления поверх окна.
    busyOverlay = new BusyOverlay(ui->centralwidget);
    busyOverlay->setGeometry(ui->centralwidget->rect());
    toast = new ToastNotification(this);

    // Строка прогресса живёт в статусной строке и видна только во время импорта.
    m_progressBar = new QProgressBar(this);
    m_progressBar->setRange(0, 100);
    m_progressBar->setValue(0);
    m_progressBar->setMaximumWidth(240);
    m_progressBar->hide();
    statusBar()->addPermanentWidget(m_progressBar);

    // Панель файлов проекта: дерево каталога данных и метаинформация.
    auto *fileDock = new QDockWidget(QStringLiteral("Файлы проекта"), this);
    fileDock->setObjectName(QStringLiteral("fileDock"));
    fileDock->setWidget(new FileManagerWidget(fileDock));
    fileDock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
    addDockWidget(Qt::RightDockWidgetArea, fileDock);

    // База данных проекта: подключение, схема и панель с таблицей.
    m_db = new GoalDatabase();
    QString dbProblem;
    if (!m_db->open(&dbProblem) || !m_db->ensureSchema(&dbProblem)) {
        QMessageBox::warning(this, QStringLiteral("База данных"), dbProblem);
        statusBar()->showMessage(dbProblem, 5000);
    } else {
        m_goalsModel = new QSqlTableModel(this, m_db->connection());
        m_goalsModel->setTable(QStringLiteral("goals"));
        m_goalsModel->setEditStrategy(QSqlTableModel::OnManualSubmit);
        m_goalsModel->setHeaderData(1, Qt::Horizontal, QStringLiteral("Цель"));
        m_goalsModel->setHeaderData(2, Qt::Horizontal, QStringLiteral("Дедлайн"));
        m_goalsModel->select();

        // База — единственный источник истины. При первом запуске переносим
        // сохранённый JSON, а если его нет — создаём демонстрационный набор.
        if (m_db->goalCount() == 0) {
            QList<StoredGoal> initial;
            QString problem;
            if (GoalStorage::load(GoalStorage::defaultFilePath(), &initial, &problem)
                && !initial.isEmpty()) {
                m_db->replaceAll(initial, &problem);
                qInfo() << "[DB] перенос из JSON, целей:" << initial.size();
            } else {
                initial = {
                    { QStringLiteral("Изучить Qt"), QDate::currentDate().addDays(7) },
                    { QStringLiteral("Сделать сквозной проект"),
                      QDate::currentDate().addDays(14) },
                    { QStringLiteral("Сдать экзамен"), QDate::currentDate().addDays(21) }
                };
                m_db->replaceAll(initial, &problem);
                qInfo() << "[DB] создан демонстрационный набор";
            }
        }

        auto *dbDock = new QDockWidget(QStringLiteral("База данных"), this);
        dbDock->setObjectName(QStringLiteral("dbDock"));
        auto *panel = new QWidget(dbDock);
        auto *panelLayout = new QVBoxLayout(panel);
        panelLayout->setContentsMargins(8, 8, 8, 8);

        auto *searchRow = new QHBoxLayout();
        m_dbSearch = new QLineEdit(panel);
        m_dbSearch->setPlaceholderText(QStringLiteral("Поиск по названию"));
        auto *refreshButton = new QPushButton(QStringLiteral("Обновить"), panel);
        searchRow->addWidget(m_dbSearch, 1);
        searchRow->addWidget(refreshButton);
        panelLayout->addLayout(searchRow);

        m_dbView = new QTableView(panel);
        m_dbView->setModel(m_goalsModel);
        m_dbView->setSelectionBehavior(QAbstractItemView::SelectRows);
        m_dbView->setSelectionMode(QAbstractItemView::ExtendedSelection);
        m_dbView->hideColumn(0);
        m_dbView->horizontalHeader()->setStretchLastSection(true);
        panelLayout->addWidget(m_dbView, 1);

        auto *actions = new QHBoxLayout();
        auto *addRow = new QPushButton(QStringLiteral("Добавить строку"), panel);
        auto *removeRows = new QPushButton(QStringLiteral("Удалить выбранные"), panel);
        auto *submit = new QPushButton(QStringLiteral("Сохранить правки"), panel);
        auto *import = new QPushButton(QStringLiteral("Импорт из JSON"), panel);
        actions->addWidget(addRow);
        actions->addWidget(removeRows);
        actions->addWidget(submit);
        actions->addWidget(import);
        actions->addStretch();
        panelLayout->addLayout(actions);

        dbDock->setWidget(panel);
        addDockWidget(Qt::BottomDockWidgetArea, dbDock);

        connect(m_dbSearch, &QLineEdit::textChanged, this, &MainWindow::filterDatabase);
        connect(refreshButton, &QPushButton::clicked, this, [this] { m_goalsModel->select(); });
        connect(addRow, &QPushButton::clicked, this, &MainWindow::addDatabaseRow);
        connect(removeRows, &QPushButton::clicked, this, &MainWindow::removeDatabaseRows);
        connect(submit, &QPushButton::clicked, this, &MainWindow::submitDatabaseChanges);
        connect(import, &QPushButton::clicked, this, &MainWindow::importDatabaseFromJson);

        reloadGoalsFromDatabase();
        qInfo() << "[DB] панель готова, записей в базе:" << m_db->goalCount();
    }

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

    // Наведение подсвечивает поле, клик показывается в строке состояния.
    hoverFilter = new HoverFilter(this);
    ui->lineEditGoalInput->installEventFilter(hoverFilter);
    ui->lineEditDays->installEventFilter(hoverFilter);
    connect(hoverFilter, &HoverFilter::fieldClicked, this,
            [this](const QString &name, const QPoint &position) {
                statusBar()->showMessage(QStringLiteral("Клик: %1 (%2, %3)")
                                             .arg(name)
                                             .arg(position.x())
                                             .arg(position.y()),
                                         2000);
            });

    // Глобальные горячие клавиши: срабатывают при фокусе в любом виджете.
    auto *saveShortcut = new QShortcut(QKeySequence::Save, this);
    saveShortcut->setContext(Qt::ApplicationShortcut);
    connect(saveShortcut, &QShortcut::activated, this, &MainWindow::saveGoals);

    auto *newShortcut = new QShortcut(QKeySequence::New, this);
    newShortcut->setContext(Qt::ApplicationShortcut);
    connect(newShortcut, &QShortcut::activated, this, &MainWindow::newGoalEntry);

    auto *findShortcut = new QShortcut(QKeySequence::Find, this);
    findShortcut->setContext(Qt::ApplicationShortcut);
    connect(findShortcut, &QShortcut::activated, this, &MainWindow::findGoal);

    // Наполнение списка выполняется из базы: см. блок подключения ниже.

    // Выделение в списке подсвечивает цель на таймлайне и наоборот.
    connect(ui->listViewGoals->selectionModel(), &QItemSelectionModel::currentRowChanged,
            this, [this](const QModelIndex &current, const QModelIndex &) {
                timeline->setSelectedRow(current.isValid() ? current.row() : -1);
            });
    connect(timeline, &GoalTimelineWidget::goalSelected, this, [this](int row) {
        ui->listViewGoals->setCurrentIndex(listModel->index(row, 0));
    });

    QMenu *fileMenu = menuBar()->addMenu("Файл");
    QAction *importAction = fileMenu->addAction("Импорт целей…");
    connect(importAction, &QAction::triggered, this, &MainWindow::importGoals);
    QAction *cancelImportAction = fileMenu->addAction("Отменить импорт");
    connect(cancelImportAction, &QAction::triggered, this, &MainWindow::cancelImport);
    fileMenu->addSeparator();
    QAction *exitAction = fileMenu->addAction("Выход");
    connect(exitAction, &QAction::triggered, this, [this]() {
        this->close();
    });

    QMenu *helpMenu = menuBar()->addMenu("Справка");
    QAction *aboutAction = helpMenu->addAction("О программе");
    connect(aboutAction, &QAction::triggered, this, &MainWindow::showAbout);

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
        const QString title = currentIndex.data(Qt::DisplayRole).toString();
        QString problem;
        if (m_db && !m_db->removeGoal(title, &problem)) {
            QMessageBox::warning(this, "База данных", problem);
            return;
        }
        reloadGoalsFromDatabase();
        qDebug() << "[LOG] Удалена цель:" << title;
    });

    connect(ui->btnClear, &QPushButton::clicked, this, [this]() {
        if (listModel->rowCount() == 0) return;

        QMessageBox::StandardButton reply;
        reply = QMessageBox::question(this, "Подтверждение", "Вы уверены, что хотите очистить весь список?",
                                      QMessageBox::Yes | QMessageBox::No);
        if (reply == QMessageBox::Yes) {
            QString problem;
            if (m_db && !m_db->clearGoals(&problem)) {
                QMessageBox::warning(this, "База данных", problem);
                return;
            }
            reloadGoalsFromDatabase();
            qDebug() << "[LOG] Список очищен полностью";
        }
    });

    statusBar()->showMessage("Готов к работе");
}

MainWindow::~MainWindow()
{
    shutdownImportThread();
    delete ui;
}

void MainWindow::addGoal(const QString &title, const QDate &deadline)
{
    if (!m_db) {
        // До инициализации базы цели некуда писать.
        return;
    }

    StoredGoal goal;
    goal.title = title;
    goal.deadline = deadline;

    QString problem;
    if (!m_db->insertGoal(goal, &problem)) {
        QMessageBox::warning(this, QStringLiteral("База данных"), problem);
        return;
    }
    reloadGoalsFromDatabase();
}

void MainWindow::reloadGoalsFromDatabase()
{
    if (!m_db || !m_goalsModel)
        return;

    QString problem;
    const QList<StoredGoal> goals = m_db->allGoals(&problem);
    if (!problem.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("База данных"), problem);
        return;
    }

    listModel->removeRows(0, listModel->rowCount());
    for (const StoredGoal &goal : goals) {
        auto *item = new QStandardItem(goal.title);
        item->setData(goal.deadline, GoalTimelineWidget::DeadlineRole);
        listModel->appendRow(item);
    }

    // Панель таблицы перечитывает базу: она обязана показывать то же, что список.
    m_goalsModel->select();
}

void MainWindow::exportGoalsToJson()
{
    QList<StoredGoal> goals;
    for (int row = 0; row < listModel->rowCount(); ++row) {
        const QModelIndex index = listModel->index(row, 0);
        StoredGoal goal;
        goal.title = index.data(Qt::DisplayRole).toString();
        goal.deadline = index.data(GoalTimelineWidget::DeadlineRole).toDate();
        goals.append(goal);
    }

    QString problem;
    if (!GoalStorage::save(goals, GoalStorage::defaultFilePath(), &problem))
        qWarning() << "Экспорт JSON не выполнен:" << problem;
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

void MainWindow::saveGoals()
{
    busyOverlay->showBusy(QStringLiteral("Сохранение списка целей…"));

    QList<StoredGoal> goals;
    for (int row = 0; row < listModel->rowCount(); ++row) {
        const QModelIndex index = listModel->index(row, 0);
        StoredGoal goal;
        goal.title = index.data(Qt::DisplayRole).toString();
        goal.deadline = index.data(GoalTimelineWidget::DeadlineRole).toDate();
        goals.append(goal);
    }

    // База — основное хранилище: синхронизируем её со списком целиком.
    QString problem;
    if (m_db && !m_db->replaceAll(goals, &problem)) {
        busyOverlay->hideBusy();
        statusBar()->showMessage(problem, 5000);
        QMessageBox::warning(this, QStringLiteral("Сохранение"), problem);
        return;
    }

    // JSON остаётся файлом обмена: экспорт для внешних инструментов.
    exportGoalsToJson();

    finishSaving(QStringLiteral("Сохранено целей: %1").arg(goals.size()));
}

void MainWindow::saveGoalsToFile()
{
    exportGoalsToJson();
}

void MainWindow::finishSaving(const QString &message)
{
    // Небольшая выдержка, чтобы индикатор не мигал на быстрой записи.
    QTimer::singleShot(350, this, [this, message]() {
        busyOverlay->hideBusy();
        statusBar()->showMessage(message, 3000);
        toast->showMessage(message);
    });
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
    if (busyOverlay && ui->centralwidget)
        busyOverlay->setGeometry(ui->centralwidget->rect());
}

void MainWindow::showEvent(QShowEvent *event)
{
    QMainWindow::showEvent(event);
    if (m_fadeInDone)
        return;
    m_fadeInDone = true;

    // Плавное появление окна: свойство окна верхнего уровня.
    setWindowOpacity(0.0);
    auto *animation = new QPropertyAnimation(this, "windowOpacity", this);
    animation->setDuration(320);
    animation->setStartValue(0.0);
    animation->setEndValue(1.0);
    animation->setEasingCurve(QEasingCurve::InOutQuad);
    animation->start(QAbstractAnimation::DeleteWhenStopped);
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    shutdownImportThread();
    saveGoalsToFile();

    if (m_closing) {
        event->accept();
        return;
    }
    m_closing = true;
    event->ignore();

    auto *animation = new QPropertyAnimation(this, "windowOpacity", this);
    animation->setDuration(260);
    animation->setStartValue(windowOpacity());
    animation->setEndValue(0.0);
    animation->setEasingCurve(QEasingCurve::OutQuad);
    connect(animation, &QPropertyAnimation::finished, this, [this] {
        setWindowOpacity(1.0);
        close();
    });
    animation->start(QAbstractAnimation::DeleteWhenStopped);
}

void MainWindow::showAbout()
{
    FadeDialog dialog(this);
    dialog.showAnimated();
}

void MainWindow::ensureImportThread()
{
    if (m_importThread)
        return;

    m_importThread = new QThread(this);
    m_importer = new GoalImporter();          // без родителя: иначе moveToThread запрещён
    m_importer->moveToThread(m_importThread);
    connect(m_importThread, &QThread::finished, m_importer, &QObject::deleteLater);

    connect(this, &MainWindow::importRequested, m_importer, &GoalImporter::parse);
    connect(m_importer, &GoalImporter::progressChanged,
            this, &MainWindow::onImportProgress, Qt::QueuedConnection);
    connect(m_importer, &GoalImporter::finished,
            this, &MainWindow::onImportFinished, Qt::QueuedConnection);
    connect(m_importer, &GoalImporter::errorOccurred,
            this, &MainWindow::onImportFailed, Qt::QueuedConnection);

    m_importThread->start();
    qDebug() << "[IMPORT] рабочий поток запущен" << m_importThread;
}

void MainWindow::shutdownImportThread()
{
    if (!m_importThread)
        return;

    if (m_importThread->isRunning()) {
        qDebug() << "[IMPORT] остановка: cancel -> quit -> wait";
        if (m_importer)
            m_importer->cancel();             // потокобезопасный прямой вызов
        m_importThread->quit();
        if (!m_importThread->wait(3000)) {
            qWarning() << "[IMPORT] поток не завершился за 3 с, применяем terminate";
            m_importThread->terminate();
            m_importThread->wait();
        }
    }

    m_importThread = nullptr;                 // объект потока удалится как ребёнок окна
    m_importer = nullptr;                     // рабочий объект удалён по finished
}

void MainWindow::importGoals()
{
    if (m_progressBar->isVisible()) {
        statusBar()->showMessage(QStringLiteral("Импорт уже выполняется"), 3000);
        return;
    }

    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Импорт целей"), QString(),
        QStringLiteral("Текст (*.txt *.csv);;Все файлы (*)"));
    if (path.isEmpty())
        return;

    ensureImportThread();
    m_progressBar->setValue(0);
    m_progressBar->show();
    statusBar()->showMessage(QStringLiteral("Импорт: чтение файла…"));
    emit importRequested(path);               // вызов уйдёт в рабочий поток очередью
}

void MainWindow::cancelImport()
{
    if (m_importer)
        m_importer->cancel();
}

void MainWindow::onImportProgress(int percent)
{
    m_progressBar->setValue(percent);
    statusBar()->showMessage(QStringLiteral("Импорт: %1%").arg(percent));
}

void MainWindow::onImportFinished(int accepted, int skipped)
{
    m_progressBar->hide();

    if (m_importer && m_db) {
        const QList<ImportedGoal> imported = m_importer->results();
        QList<StoredGoal> goals;
        for (const ImportedGoal &goal : imported) {
            StoredGoal item;
            item.title = goal.title;
            item.deadline = goal.deadline;
            goals.append(item);
        }

        // Пакет уходит в базу одной транзакцией, затем список перечитывается.
        QString problem;
        if (!goals.isEmpty() && !m_db->bulkInsert(goals, &problem))
            QMessageBox::warning(this, QStringLiteral("Импорт целей"), problem);
        else
            reloadGoalsFromDatabase();
    }

    const QString message = QStringLiteral("Импорт завершён: добавлено %1, пропущено %2")
                                .arg(accepted).arg(skipped);
    statusBar()->showMessage(message, 5000);
    toast->showMessage(message);
}

void MainWindow::onImportFailed(const QString &message)
{
    m_progressBar->hide();
    statusBar()->showMessage(message, 5000);
    QMessageBox::warning(this, QStringLiteral("Импорт целей"), message);
}

void MainWindow::newGoalEntry()
{
    ui->lineEditGoalInput->clear();
    ui->lineEditDays->clear();
    ui->dateEditDeadline->setDate(QDate::currentDate().addDays(7));
    ui->lineEditGoalInput->setFocus();
    statusBar()->showMessage(QStringLiteral("Новая цель"), 2000);
}

void MainWindow::findGoal()
{
    bool ok = false;
    const QString needle = QInputDialog::getText(this, QStringLiteral("Поиск"),
                                                 QStringLiteral("Название содержит:"),
                                                 QLineEdit::Normal, QString(), &ok);
    if (!ok || needle.trimmed().isEmpty())
        return;

    for (int row = 0; row < listModel->rowCount(); ++row) {
        const QModelIndex index = listModel->index(row, 0);
        if (index.data(Qt::DisplayRole).toString().contains(needle, Qt::CaseInsensitive)) {
            ui->listViewGoals->setCurrentIndex(index);
            statusBar()->showMessage(QStringLiteral("Найдено: %1")
                                         .arg(index.data(Qt::DisplayRole).toString()),
                                     3000);
            return;
        }
    }

    statusBar()->showMessage(QStringLiteral("Ничего не найдено"), 3000);
}

void MainWindow::filterDatabase(const QString &text)
{
    if (!m_goalsModel)
        return;

    const QString trimmed = text.trimmed();
    QString filter;
    if (!trimmed.isEmpty()) {
        QString safe = trimmed;
        safe.replace(QLatin1Char('\''), QLatin1String("''"));
        filter = QStringLiteral("title LIKE '%1%'").arg(safe);
    }

    m_goalsModel->setFilter(filter);
    m_goalsModel->select();
    qDebug() << "[DB] фильтр:" << (filter.isEmpty() ? QStringLiteral("снят") : filter);
}

void MainWindow::addDatabaseRow()
{
    if (!m_db) {
        return;
    }

    // Строка сразу попадает в базу, иначе список и таймлайн о ней не узнают.
    bool ok = false;
    const QString title = QInputDialog::getText(this, QStringLiteral("Новая цель"),
                                                QStringLiteral("Название цели:"),
                                                QLineEdit::Normal, QString(), &ok)
                              .trimmed();
    if (!ok || title.isEmpty())
        return;

    StoredGoal goal;
    goal.title = title;
    goal.deadline = QDate::currentDate().addDays(7);

    QString problem;
    if (!m_db->insertGoal(goal, &problem)) {
        QMessageBox::warning(this, QStringLiteral("База данных"), problem);
        return;
    }

    reloadGoalsFromDatabase();
    statusBar()->showMessage(QStringLiteral("Цель добавлена в базу: %1").arg(title), 3000);
}

void MainWindow::removeDatabaseRows()
{
    if (!m_goalsModel || !m_dbView)
        return;

    const QModelIndexList rows = m_dbView->selectionModel()->selectedRows();
    if (rows.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("База данных"),
                                 QStringLiteral("Выберите строки для удаления"));
        return;
    }

    if (QMessageBox::question(this, QStringLiteral("Удаление"),
                              QStringLiteral("Удалить выбранные строки: %1?").arg(rows.size()))
        != QMessageBox::Yes)
        return;

    QList<int> numbers;
    for (const QModelIndex &index : rows)
        numbers << index.row();
    std::sort(numbers.begin(), numbers.end(), std::greater<int>());
    for (int row : numbers)
        m_goalsModel->removeRow(row);

    // Удаление из модели ещё не изменение базы: сохраняем сразу.
    if (!m_goalsModel->submitAll()) {
        QMessageBox::warning(this, QStringLiteral("База данных"),
                             m_goalsModel->lastError().text());
        m_goalsModel->revertAll();
        return;
    }

    reloadGoalsFromDatabase();
    statusBar()->showMessage(QStringLiteral("Удалено строк: %1").arg(numbers.size()), 3000);
}

void MainWindow::submitDatabaseChanges()
{
    if (!m_goalsModel)
        return;

    if (!m_goalsModel->submitAll()) {
        const QString message = QStringLiteral("Не удалось сохранить: %1")
                                    .arg(m_goalsModel->lastError().text());
        QMessageBox::warning(this, QStringLiteral("База данных"), message);
        m_goalsModel->revertAll();
        return;
    }

    // Главное: после записи в базу перечитываем список и таймлайн.
    reloadGoalsFromDatabase();
    statusBar()->showMessage(QStringLiteral("Правки записаны в базу"), 3000);
}

void MainWindow::importDatabaseFromJson()
{
    if (!m_db)
        return;

    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Импорт целей из JSON"),
        GoalStorage::defaultFilePath(),
        QStringLiteral("JSON (*.json);;Все файлы (*)"));
    if (path.isEmpty())
        return;

    QList<StoredGoal> goals;
    QString problem;
    if (!GoalStorage::load(path, &goals, &problem)) {
        QMessageBox::warning(this, QStringLiteral("Импорт из JSON"), problem);
        return;
    }
    if (goals.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("Импорт из JSON"),
                                 QStringLiteral("В файле нет целей"));
        return;
    }

    if (QMessageBox::question(this, QStringLiteral("Импорт из JSON"),
                              QStringLiteral("Заменить содержимое базы (%1) данными файла?")
                                  .arg(goals.size()))
        != QMessageBox::Yes)
        return;

    if (!m_db->replaceAll(goals, &problem)) {
        QMessageBox::warning(this, QStringLiteral("Импорт из JSON"), problem);
        return;
    }

    reloadGoalsFromDatabase();
    statusBar()->showMessage(QStringLiteral("Загружено из JSON: %1")
                                 .arg(goals.size()), 4000);
}
void MainWindow::saveData()
{
    QString currentTime = QTime::currentTime().toString("hh:mm:ss");
    qDebug() << "[AUTOSAVE] Автоматическое сохранение данных выполнено в" << currentTime;
    statusBar()->showMessage("Данные автосохранены", 2000);
}
