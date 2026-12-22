#include <QJsonDocument>
#include <QHeaderView>
#include <QButtonGroup>
#include <QCalendarWidget>
#include <QGridLayout>
#include <QToolButton>
#include <QScrollArea>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QPainter>
#include <QJsonObject>
#include <QSignalBlocker>
#include "../models/itemmodel.h"
#include "../core/settings.h"
#include "adddialog.h"
#include "editdialog.h"
#include <QApplication>
#include "../ui/theme.h"
#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "../widgets/goaltimelinewidget.h"
#include "../widgets/busyoverlay.h"
#include "../widgets/toastnotification.h"
#include "../widgets/fadedialog.h"
#include "../core/numericfilter.h"
#include "../core/hoverfilter.h"
#include "../threads/goalimporter.h"
#include "../core/goalcalculator.h"
#include "../core/goalvalidator.h"
#include "../storage/goalstorage.h"
#include "../storage/goaldatabase.h"
#include "../network/udpsync.h"
#include "../api/holidayclient.h"
#include "../storage/projectio.h"
#include "../widgets/filemanagerwidget.h"
#include "../widgets/toolspanel.h"
#include <QCloseEvent>
#include <QDebug>
#include <QFileInfo>
#include <QTime>
#include <QDate>
#include <QDir>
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
#include <QIntValidator>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QPropertyAnimation>
#include <QResizeEvent>
#include <QShortcut>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QStandardPaths>
#include "../storage/goalsqlmodel.h"
#include <QTableWidget>
#include <QLocale>
#include <QShowEvent>
#include <QSpinBox>
#include <QTableView>
#include <QThread>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QListWidget>
#include <QSortFilterProxyModel>
#include <QStyle>
#include <QLabel>
#include <QPlainTextEdit>
#include <QStyledItemDelegate>
#include <QTextStream>
#include <QItemSelectionModel>

#include <algorithm>
#include <functional>

namespace {
constexpr int WELCOME_DURATION_MS = 2000;
constexpr int WELCOME_TRANSITION_MS = 500;
constexpr int MAX_DEADLINE_OFFSET_DAYS = 3650;
constexpr int AUTOSAVE_INTERVAL_MS = 60000;
constexpr int IMPORT_STOP_TIMEOUT_MS = 3000;
constexpr int SAVE_OVERLAY_DELAY_MS = 350;
constexpr int WINDOW_CLOSE_FADE_MS = 260;
constexpr int BRIEF_STATUS_MS = 2000;
constexpr int STATUS_MESSAGE_MS = 3000;
constexpr int NETWORK_STATUS_MS = 4000;
constexpr int EXTENDED_STATUS_MS = 5000;
constexpr int HOLIDAY_CACHE_MAX_AGE_SECONDS = 3600;
constexpr int DEFAULT_DEADLINE_OFFSET_DAYS = 7;
constexpr int COMPACT_FILTER_WIDTH_PX = 850;
constexpr int MAX_TITLE_LENGTH_CHARS = 200;
constexpr int MAX_SYNC_NAME_LENGTH_CHARS = 32;
constexpr int MAX_SYNC_MESSAGE_LENGTH_CHARS = 500;
constexpr int MIN_CHAT_PORT = 1024;
constexpr int MAX_CHAT_PORT = 65535;
constexpr int DEFAULT_CHAT_PORT = 45460;
constexpr int DEFAULT_PEER_PORT = 45461;
constexpr int STEPS_ROLE = ItemModel::StepsRole;
constexpr int STATUS_ROLE = ItemModel::StatusRole;
// Рисует приветствие поверх главного окна.
class StartupWelcome final : public QWidget {
public:
    explicit StartupWelcome(QWidget *parent) : QWidget(parent)
    {
        setObjectName(QStringLiteral("startupWelcome"));
        auto *animation = new QVariantAnimation(this);
        animation->setStartValue(0);
        animation->setEndValue(WELCOME_DURATION_MS);
        animation->setDuration(WELCOME_DURATION_MS);
        connect(animation, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) {
            elapsed = value.toInt();
            update();
        });
        connect(animation, &QVariantAnimation::finished, this, &QObject::deleteLater);
        animation->start();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setOpacity(1.0 - QEasingCurve(QEasingCurve::InOutQuad).valueForProgress(
            std::clamp((elapsed - WELCOME_DURATION_MS + WELCOME_TRANSITION_MS) / double(WELCOME_TRANSITION_MS), 0.0, 1.0)));
        painter.fillRect(rect(), palette().base());
        auto titleFont = font();
        titleFont.setPixelSize(29);
        titleFont.setBold(true);
        painter.setFont(titleFont);
        painter.setPen(palette().text().color());
        const int titleHeight = painter.fontMetrics().height();
        const int top = (height() - 112 - 12 - titleHeight) / 2;
        const int size = 82 + qRound(26 * QEasingCurve(QEasingCurve::OutCubic).valueForProgress(
            std::min(elapsed / double(WELCOME_TRANSITION_MS), 1.0)));
        icon.paint(&painter, QRect((width() - size) / 2, top + (112 - size) / 2, size, size));
        painter.drawText(QRect(0, top + 124, width(), titleHeight),
                         Qt::AlignCenter, tr("Менеджер целей"));
    }

private:
    const QIcon icon{QStringLiteral(":/app/goal-manager.png")};
    int elapsed = 0;
};

// Отбирает и сортирует цели, сохраняя их шаги.
class GoalFilter : public QSortFilterProxyModel {
public:
    using QSortFilterProxyModel::QSortFilterProxyModel;
    void setStatus(int value) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
        beginFilterChange();
        status = value;
        endFilterChange(Direction::Rows);
#else
        status = value;
        invalidateFilter();
#endif
    }
protected:
    bool lessThan(const QModelIndex &left, const QModelIndex &right) const override {
        // Шаги сохраняют порядок ввода в обоих направлениях сортировки целей.
        if (left.parent().isValid())
            return sortOrder() == Qt::AscendingOrder ? left.row() < right.row() : left.row() > right.row();
        if (left.column() == 1)
            return left.data(ItemModel::DeadlineRole).toDate() < right.data(ItemModel::DeadlineRole).toDate();
        if (left.column() == 2)
            return left.data(Qt::UserRole).toInt() < right.data(Qt::UserRole).toInt();
        return QSortFilterProxyModel::lessThan(left, right);
    }

    bool filterAcceptsRow(int row, const QModelIndex &parent) const override {
        if (parent.isValid()) return true;
        const auto goal = sourceModel()->index(row, 0, parent);
        return (!status || goal.data(STATUS_ROLE).toInt() == status)
            && QSortFilterProxyModel::filterAcceptsRow(row, parent);
    }
private:
    int status = 0;
};

// Сохраняет незавершённый или ошибочный ввод до подтверждения правки.
class DeadlineDateEdit final : public QDateEdit {
public:
    using QDateEdit::QDateEdit;

    QValidator::State validate(QString &text, int &position) const override
    {
        // Qt может заменить 30 февраля последним днём месяца при проверке.
        // Проверяем копию, чтобы ошибочная дата осталась в поле до отказа.
        QString checked = text;
        int checkedPosition = position;
        const auto state = QDateEdit::validate(checked, checkedPosition);
        if (state == QValidator::Acceptable && !locale().toDate(text, displayFormat()).isValid())
            return QValidator::Intermediate;
        return state;
    }

    bool hasValidDate() const
    {
        const QDate value = locale().toDate(text(), displayFormat());
        return value.isValid() && value >= minimumDate() && value <= maximumDate();
    }
};

// Редактирует дату календарём и передаёт модели дату ISO.
class DeadlineEditor final : public QStyledItemDelegate {
public:
    DeadlineEditor(GoalSqlModel *model, QObject *parent)
        : QStyledItemDelegate(parent), m_model(model)
    {
    }

    QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &, const QModelIndex &) const override
    {
        auto *editor = new DeadlineDateEdit(parent);
        editor->setDisplayFormat("dd.MM.yyyy");
        editor->setCalendarPopup(true);
        editor->setKeyboardTracking(false);
        connect(editor->findChild<QLineEdit *>(), &QLineEdit::inputRejected, m_model,
                [model = m_model] { model->reportInvalidDeadline(tr("ДД.ММ.ГГГГ")); });
        return editor;
    }

    void setEditorData(QWidget *editor, const QModelIndex &index) const override
    {
        auto date = QDate::fromString(index.data(Qt::EditRole).toString(), Qt::ISODate);
        static_cast<QDateEdit *>(editor)->setDate(date.isValid() ? date : QDate::currentDate());
    }

    void setModelData(QWidget *editor, QAbstractItemModel *model, const QModelIndex &index) const override
    {
        auto *dateEdit = static_cast<QDateEdit *>(editor);
        if (dateEdit->hasAcceptableInput())
            model->setData(index, dateEdit->date().toString(Qt::ISODate), Qt::EditRole);
    }

    QString displayText(const QVariant &value, const QLocale &) const override
    {
        const auto date = QDate::fromString(value.toString(), Qt::ISODate);
        return date.isValid() ? date.toString("dd.MM.yyyy") : value.toString();
    }

protected:
    bool eventFilter(QObject *object, QEvent *event) override
    {
        auto *editor = dynamic_cast<DeadlineDateEdit *>(object);
        if (editor) {
            bool finishing = event->type() == QEvent::FocusOut
                && static_cast<QFocusEvent *>(event)->reason() != Qt::PopupFocusReason;
            if (event->type() == QEvent::KeyPress) {
                const int key = static_cast<QKeyEvent *>(event)->key();
                finishing = key == Qt::Key_Return || key == Qt::Key_Enter
                    || key == Qt::Key_Tab || key == Qt::Key_Backtab;
            }
            // Проверяем до автокоррекции QDateEdit, иначе причина отказа теряется.
            if (finishing && !editor->hasValidDate()) {
                m_model->reportInvalidDeadline(tr("ДД.ММ.ГГГГ"));
                emit closeEditor(editor);
                return true;
            }
        }
        return QStyledItemDelegate::eventFilter(object, event);
    }

private:
    GoalSqlModel *m_model;
};

// Рисует процент выполнения в строке цели.
class ProgressDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter *p, const QStyleOptionViewItem &opt, const QModelIndex &idx) const override {
        if (idx.parent().isValid() || idx.data(Qt::UserRole).toInt() < 0) {
            QStyledItemDelegate::paint(p,opt,idx);
            return;
        }
        auto rect = opt.rect.adjusted(8,0,-55,0);
        rect.setTop(opt.rect.center().y()-3);
        rect.setHeight(6);
        p->save();
        p->setPen(Qt::NoPen);
        p->setBrush(QColor("#D7E1EC"));
        p->drawRoundedRect(rect,3,3);
        rect.setWidth(rect.width()*idx.data(Qt::UserRole).toInt()/100);
        p->setBrush(QColor("#245BC0"));
        p->drawRoundedRect(rect,3,3);
        p->setPen(opt.palette.text().color());
        p->drawText(opt.rect.adjusted(0,0,-8,0),Qt::AlignRight|Qt::AlignVCenter,idx.data().toString());
        p->restore();
    }
};
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , autoSaveTimer(new QTimer(this))
    , listModel(new ItemModel(this))
    , timeline(nullptr)
    , numericFilter(nullptr)
    , hoverFilter(nullptr)
    , busyOverlay(nullptr)
    , toast(nullptr)
{
    ui->setupUi(this);
    const QSize savedSize = Settings::windowSize();
    if (savedSize.isValid() && !savedSize.isEmpty())
        resize(savedSize);

    // Валидация полей ввода: недопустимые символы и диапазоны отсекаются до сохранения.
    ui->lineEditGoalInput->setValidator(new QRegularExpressionValidator(
        QRegularExpression(QStringLiteral("[^;]{0,%1}").arg(MAX_TITLE_LENGTH_CHARS)), this));
    ui->lineEditDays->setValidator(new QIntValidator(1, MAX_DEADLINE_OFFSET_DAYS, this));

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

    // Выдвижная панель справа: в ней живут блоки, убранные из основного окна.
    m_tools = new ToolsPanel(ui->centralwidget);
    m_tools->addPage(QStringLiteral("Файлы проекта"), new FileManagerWidget(m_tools));

    // База данных проекта: подключение, схема и панель с таблицей.
    const QString databasePath = GoalDatabase::databasePath();
    const bool firstDatabaseRun = !QFileInfo::exists(databasePath);
    m_db = new GoalDatabase(QStringLiteral("goalsdb"), databasePath);
    QString dbProblem;
    if (!m_db->open(&dbProblem) || !m_db->ensureSchema(&dbProblem)) {
        QMessageBox::warning(this, QStringLiteral("База данных"), dbProblem);
        statusBar()->showMessage(dbProblem, EXTENDED_STATUS_MS);
    } else {
        auto *sqlModel = new GoalSqlModel(this, m_db->connection());
        m_goalsModel = sqlModel;
        connect(sqlModel, &GoalSqlModel::validationFailed, this,
                [this](const QString &message) { statusBar()->showMessage(message, EXTENDED_STATUS_MS); });
        m_goalsModel->setTable(QStringLiteral("goals"));
        m_goalsModel->setEditStrategy(QSqlTableModel::OnManualSubmit);
        m_goalsModel->setHeaderData(1, Qt::Horizontal, QStringLiteral("Цель"));
        m_goalsModel->setHeaderData(2, Qt::Horizontal, QStringLiteral("Дедлайн"));
        m_goalsModel->select();

        // База — единственный источник истины. При первом запуске переносим
        // сохранённый JSON, а если его нет — создаём демонстрационный набор.
        if (firstDatabaseRun && m_db->goalCount() == 0) {
            QList<StoredGoal> initial;
            QString problem;
            const bool migrated = GoalStorage::load(GoalStorage::defaultFilePath(), &initial, &problem);
            if (!migrated) {
                initial = {
                    { QStringLiteral("Изучить Qt"), QDate::currentDate().addDays(7) },
                    { QStringLiteral("Сделать сквозной проект"),
                      QDate::currentDate().addDays(14) },
                    { QStringLiteral("Сдать экзамен"), QDate::currentDate().addDays(21) },
                    { QStringLiteral("Подготовить портфолио"), QDate::currentDate().addDays(28) },
                    { QStringLiteral("Разобрать учебные материалы"), QDate::currentDate().addDays(3) },
                    { QStringLiteral("Проверить срок подачи заявки"), QDate::currentDate().addDays(1) }
                };
            }
            if (!m_db->replaceAll(initial, &problem))
                qWarning() << "[DB] не удалось инициализировать цели:" << problem;
            else if (migrated)
                qInfo() << "[DB] перенос из JSON, целей:" << initial.size();
            else
                qInfo() << "[DB] создан демонстрационный набор";
        }

        auto *panel = new QWidget(m_tools);
        auto *panelLayout = new QVBoxLayout(panel);
        panelLayout->setContentsMargins(0, 0, 0, 0);

        auto *searchRow = new QHBoxLayout();
        m_dbSearch = new QLineEdit(panel);
        m_dbSearch->setPlaceholderText(QStringLiteral("Поиск по названию"));
        auto *refreshButton = new QPushButton(QStringLiteral("Обновить"), panel);
        searchRow->addWidget(m_dbSearch, 1);
        searchRow->addWidget(refreshButton);
        panelLayout->addLayout(searchRow);

        m_dbView = new QTableView(panel);
        auto *tableSort = new QSortFilterProxyModel(m_dbView);
        tableSort->setSourceModel(m_goalsModel);
        m_dbView->setModel(tableSort);
        m_dbView->setSortingEnabled(true);
        m_dbView->sortByColumn(1, Qt::AscendingOrder);
        m_dbView->setObjectName("databaseGoals");
        m_dbView->setItemDelegateForColumn(m_goalsModel->fieldIndex("deadline"),
                                           new DeadlineEditor(m_goalsModel, m_dbView));
        m_dbView->setSelectionBehavior(QAbstractItemView::SelectRows);
        m_dbView->setSelectionMode(QAbstractItemView::ExtendedSelection);
        m_dbView->hideColumn(0);
        m_dbView->hideColumn(3);
        m_dbView->horizontalHeader()->setStretchLastSection(true);
        panelLayout->addWidget(m_dbView, 1);

        auto *actions = new QGridLayout();
        auto *addRow = new QPushButton(QStringLiteral("Добавить строку"), panel);
        auto *removeRows = new QPushButton(QStringLiteral("Удалить выбранные"), panel);
        auto *submit = new QPushButton(QStringLiteral("Сохранить правки"), panel);
        auto *import = new QPushButton(QStringLiteral("Импорт из JSON"), panel);
        actions->addWidget(addRow,0,0);
        actions->addWidget(removeRows,0,1);
        actions->addWidget(submit,1,0);
        actions->addWidget(import,1,1);
        panelLayout->addLayout(actions);

        m_tools->addPage(QStringLiteral("База данных"), panel);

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
    auto *scroll = new QScrollArea(ui->timelineHost);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    scroll->setWidget(timeline);
    ui->timelineHostLayout->addWidget(scroll);
    auto *legend = new QLabel(ui->timelineHost);
    legend->setTextFormat(Qt::RichText);
    legend->setWordWrap(true);
    legend->setText(tr("<span style='color:#258450'>●</span> 4 дня и больше &nbsp;&nbsp; "
                       "<span style='color:#EDBA30'>●</span> 2–3 дня &nbsp;&nbsp; "
                       "<span style='color:#C53536'>●</span> до 1 дня или просрочено"));
    ui->timelineHostLayout->insertWidget(0, legend);
    ui->timelineCardLayout->setStretch(1,1);

    connect(autoSaveTimer, &QTimer::timeout, this, &MainWindow::saveData);
    autoSaveTimer->start(AUTOSAVE_INTERVAL_MS);

    auto *goalFilter = new GoalFilter(this);
    goalFilter->setSourceModel(listModel);
    goalFilter->setFilterCaseSensitivity(Qt::CaseInsensitive);
    ui->listViewGoals->setModel(goalFilter);
    ui->listViewGoals->setSortingEnabled(true);
    ui->listViewGoals->sortByColumn(1, Qt::AscendingOrder);
    ui->listViewGoals->setAnimated(true);
    ui->listViewGoals->setSelectionMode(QAbstractItemView::SingleSelection);
    connect(ui->goalSearch, &QLineEdit::textChanged,
            goalFilter, &QSortFilterProxyModel::setFilterFixedString);
    connect(ui->btnNewGoal, &QPushButton::clicked, this, &MainWindow::newGoalEntry);
    ui->btnDelete->setEnabled(false);
    ui->listViewGoals->setItemDelegateForColumn(2,new ProgressDelegate(this));
    ui->listViewGoals->setEditTriggers(QAbstractItemView::NoEditTriggers);
    ui->listViewGoals->setSelectionBehavior(QAbstractItemView::SelectRows);
    ui->listViewGoals->header()->setStretchLastSection(false);
    ui->listViewGoals->header()->setSectionResizeMode(0,QHeaderView::Stretch);
    ui->listViewGoals->setColumnWidth(1,185);
    ui->listViewGoals->setColumnWidth(2,155);
    connect(ui->statusFilter,&QComboBox::currentIndexChanged,goalFilter,&GoalFilter::setStatus);

    ui->dateEditDeadline->setMinimumDate(QDate::currentDate());
    ui->dateEditDeadline->setDate(QDate::currentDate().addDays(DEFAULT_DEADLINE_OFFSET_DAYS));

    // Срок можно ввести числом дней вместо выбора даты. Фильтр блокирует
    // всё, кроме цифр, ещё до того, как символ попадёт в поле.
    numericFilter = new NumericFilter(this);
    ui->lineEditDays->installEventFilter(numericFilter);
    connect(numericFilter, &NumericFilter::inputBlocked, this, [this](const QString &reason) {
        statusBar()->showMessage(QStringLiteral("Заблокировано: %1").arg(reason), STATUS_MESSAGE_MS);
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
                                         BRIEF_STATUS_MS);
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
    const auto updateSelection = [this, goalFilter] {
        QModelIndex current = goalFilter->mapToSource(ui->listViewGoals->currentIndex());
        const bool deleteEnabled = current.isValid() && !current.parent().isValid();
        if (current.parent().isValid())
            current = current.parent();
        current = current.siblingAtColumn(0);
        timeline->setSelectedRow(current.row());
        ui->btnDelete->setEnabled(deleteEnabled);
        ui->goalTitle->setText(current.isValid() ? current.data().toString()
                                                : QStringLiteral("Цель не выбрана"));
        const QDate deadline = current.data(GoalTimelineWidget::DEADLINE_ROLE).toDate();
        if (!deadline.isValid()) {
            ui->goalDeadline->setText(current.isValid() ? QStringLiteral("Срок не задан")
                                                        : QStringLiteral("Выберите цель в списке"));
            return;
        }
        const QString date = deadline.toString(QStringLiteral("dd.MM.yyyy"));
        ui->goalDeadline->setText(deadline < QDate::currentDate()
                                     ? QStringLiteral("Срок истёк · %1").arg(date)
                                     : QStringLiteral("Срок · %1").arg(date));
    };
    connect(ui->listViewGoals->selectionModel(), &QItemSelectionModel::currentChanged,
            this, updateSelection);
    connect(listModel, &QAbstractItemModel::dataChanged, this, updateSelection);
    connect(timeline, &GoalTimelineWidget::goalSelected, this, [this, goalFilter](int row) {
        const QModelIndex source = listModel->index(row, 0);
        if (!goalFilter->mapFromSource(source).isValid())
            { ui->goalSearch->clear(); ui->statusFilter->setCurrentIndex(0); }
        ui->listViewGoals->setCurrentIndex(goalFilter->mapFromSource(source));
    });

    QMenu *fileMenu = menuBar()->addMenu("Файл");
    QAction *importAction = fileMenu->addAction("Импорт целей…");
    connect(importAction, &QAction::triggered, this, &MainWindow::importGoals);
    QAction *cancelImportAction = fileMenu->addAction("Отменить импорт");
    connect(cancelImportAction, &QAction::triggered, this, &MainWindow::cancelImport);
    fileMenu->addSeparator();

    QAction *exportJsonAction = fileMenu->addAction("Экспорт проекта в JSON…");
    connect(exportJsonAction, &QAction::triggered, this, &MainWindow::exportProjectJson);
    QAction *importJsonAction = fileMenu->addAction("Импорт проекта из JSON…");
    connect(importJsonAction, &QAction::triggered, this, &MainWindow::importProjectJson);
    QAction *exportXmlAction = fileMenu->addAction("Экспорт проекта в XML…");
    connect(exportXmlAction, &QAction::triggered, this, &MainWindow::exportProjectXml);
    QAction *importXmlAction = fileMenu->addAction("Импорт проекта из XML…");
    connect(importXmlAction, &QAction::triggered, this, &MainWindow::importProjectXml);
    QAction *compareAction = fileMenu->addAction("Сравнить JSON и XML…");
    connect(compareAction, &QAction::triggered, this, &MainWindow::compareFormats);

    fileMenu->addSeparator();
    QAction *exitAction = fileMenu->addAction("Выход");
    connect(exitAction, &QAction::triggered, this, [this]() {
        this->close();
    });

    QMenu *helpMenu = menuBar()->addMenu("Справка");
    QAction *aboutAction = helpMenu->addAction("О программе");
    connect(aboutAction, &QAction::triggered, this, &MainWindow::showAbout);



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
        if (!currentIndex.isValid() || currentIndex.parent().isValid()) {
            QMessageBox::information(this, "Внимание", "Выберите цель для удаления.");
            return;
        }
        const QString title = currentIndex.siblingAtColumn(0).data(Qt::DisplayRole).toString();
        if (QMessageBox::question(this, QStringLiteral("Удаление цели"),
                                  QStringLiteral("Удалить цель «%1»?").arg(title),
                                  QMessageBox::Yes | QMessageBox::No,
                                  QMessageBox::No) != QMessageBox::Yes)
            return;
        QString problem;
        if (m_db && !m_db->removeGoal(title, &problem)) {
            QMessageBox::warning(this, "База данных", problem);
            return;
        }
        reloadGoalsFromDatabase();
        toast->showMessage(tr("Цель удалена: %1").arg(title));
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
            toast->showMessage(tr("Список целей очищен"));
            qDebug() << "[LOG] Список очищен полностью";
        }
    });

    const auto selectedGoal = [this, goalFilter] {
        const auto current = goalFilter->mapToSource(ui->listViewGoals->currentIndex());
        return current.parent().isValid() ? current.parent() : current.siblingAtColumn(0);
    };
    const auto storeSteps = [this](const QModelIndex &goal, const QJsonArray &steps) {
        QString error;
        if (!m_db->updateSteps(goal.data().toString(), steps, &error)) {
            QMessageBox::warning(this, tr("Сохранение шагов"), error);
            return false;
        }
        listModel->updateSteps(goal.row(), steps);
        return true;
    };
    auto *addStep = addAction(tr("Добавить шаг"), this, [this, selectedGoal, storeSteps, goalFilter] {
        const QPersistentModelIndex goal = selectedGoal();
        if (!goal.isValid())
            return;
        bool ok;
        const auto title = QInputDialog::getText(this, tr("Добавить шаг"), tr("Название шага"),
                                              QLineEdit::Normal, {}, &ok).trimmed();
        if (!ok || title.isEmpty() || !goal.isValid())
            return;
        auto steps = goal.data(STEPS_ROLE).toJsonArray();
        steps.append(QJsonObject{{"title", title}, {"done", false}});
        if (storeSteps(goal, steps))
            ui->listViewGoals->expand(goalFilter->mapFromSource(goal));
    });
    auto *removeGoal = new QAction(tr("Удалить цель"), ui->listViewGoals);
    removeGoal->setShortcut(QKeySequence("Ctrl+D"));
    removeGoal->setShortcutContext(Qt::WidgetWithChildrenShortcut);
    ui->listViewGoals->addAction(removeGoal);
    connect(removeGoal, &QAction::triggered, this, [this] { ui->btnDelete->click(); });
    const auto enableActions = [this, selectedGoal, addStep, removeGoal] {
        addStep->setEnabled(selectedGoal().isValid());
        const auto current = ui->listViewGoals->currentIndex();
        removeGoal->setEnabled(current.isValid() && !current.parent().isValid());
    };
    connect(ui->listViewGoals->selectionModel(), &QItemSelectionModel::currentChanged,
            this, enableActions);
    connect(listModel, &QAbstractItemModel::modelReset, this, enableActions);
    enableActions();
    connect(listModel, &ItemModel::stepToggled, this, [this, storeSteps](int goalRow, int stepRow, bool completed) {
        const auto goal = listModel->index(goalRow, 0);
        auto steps = goal.data(STEPS_ROLE).toJsonArray();
        auto step = steps.at(stepRow).toObject();
        if (step.value("done").toBool() == completed)
            return;
        step["done"] = completed;
        steps[stepRow] = step;
        storeSteps(goal, steps);
    });
    auto *viewMenu = menuBar()->addMenu(tr("Вид"));
    auto *dark = viewMenu->addAction(tr("Тёмная тема"));
    dark->setCheckable(true);
    const auto applyTheme = [](bool enabled) {
        qApp->setPalette(appPalette(enabled));
        qApp->setStyleSheet(appStyleSheet(enabled));
        Settings::setDarkTheme(enabled);
    };
    dark->setChecked(Settings::darkTheme());
    applyTheme(dark->isChecked());
    connect(dark,&QAction::toggled,this,applyTheme);
    auto *statusButtons = new QButtonGroup(this);
    ui->statusFilter->setItemText(0,tr("Все"));
    for (int i = 0; i < ui->statusFilter->count(); ++i) {
        auto *button = new QPushButton(ui->statusFilter->itemText(i),ui->cardGoals);
        button->setObjectName("statusButton");
        button->setCheckable(true);
        statusButtons->addButton(button,i);
        ui->goalSearchRow->addWidget(button);
    }
    statusButtons->button(0)->setChecked(true);
    connect(statusButtons,&QButtonGroup::idClicked,ui->statusFilter,&QComboBox::setCurrentIndex);
    connect(ui->statusFilter,&QComboBox::currentIndexChanged,this,[statusButtons](int id){
        statusButtons->button(id)->setChecked(true);
    });
    const auto fitFilters = [this,statusButtons] {
        const bool compact = width() < COMPACT_FILTER_WIDTH_PX;
        ui->statusFilter->setVisible(compact);
        for (auto *button : statusButtons->buttons()) button->setVisible(!compact);
    };
    connect(this,&MainWindow::windowWidthChanged,this,fitFilters);
    fitFilters();
    auto *emptyHint = new QLabel(ui->cardGoals);
    emptyHint->setAlignment(Qt::AlignCenter);
    ui->goalsCardLayout->insertWidget(2,emptyHint);
    auto *emptyAction = new QPushButton(ui->cardGoals);
    ui->goalsCardLayout->insertWidget(3,emptyAction,0,Qt::AlignCenter);
    const auto updateEmpty = [this,goalFilter,emptyHint,emptyAction] {
        bool empty = goalFilter->rowCount()==0;
        emptyHint->setVisible(empty);
        emptyAction->setVisible(empty);
        emptyHint->setText(listModel->rowCount() ? tr("Цели не найдены") : tr("Список целей пуст"));
        emptyAction->setText(listModel->rowCount() ? tr("Сбросить фильтры") : tr("Создать цель"));
    };
    connect(goalFilter,&QAbstractItemModel::rowsInserted,this,updateEmpty);
    connect(goalFilter,&QAbstractItemModel::rowsRemoved,this,updateEmpty);
    connect(goalFilter,&QAbstractItemModel::modelReset,this,updateEmpty);
    connect(emptyAction,&QPushButton::clicked,this,[this] {
        if (!listModel->rowCount()) newGoalEntry();
        else { ui->goalSearch->clear(); ui->statusFilter->setCurrentIndex(0); }
    });
    updateEmpty();
    ui->labelGoalsTitleRow->setStretch(0,1);
    ui->listViewGoals->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(ui->listViewGoals,&QTreeView::customContextMenuRequested,this,
            [this,addStep,removeGoal,selectedGoal](const QPoint &point){
        const auto index = ui->listViewGoals->indexAt(point);
        if (!index.isValid()) return;
        ui->listViewGoals->setCurrentIndex(index);
        QMenu menu(this);
        menu.addAction(addStep);
        menu.addAction(tr("Редактировать цель"),this,[this,selectedGoal]{
            const QPersistentModelIndex goal = selectedGoal();
            if (!goal.isValid())
                return;
            EditDialog dialog(goal.data().toString(), goal.data(ItemModel::DeadlineRole).toDate(), this);
            if (dialog.exec() != QDialog::Accepted || !goal.isValid())
                return;
            QString error;
            if (!m_db->updateGoal(goal.data().toString(), dialog.title(), dialog.deadline(), &error)) {
                QMessageBox::warning(this, tr("Редактирование"), error);
                return;
            }
            reloadGoalsFromDatabase();
        });
        menu.addAction(removeGoal);
        menu.exec(ui->listViewGoals->viewport()->mapToGlobal(point));
    });
    setupToolsMenu();
    setupSyncPanel();
    setupHolidayPanel();

    statusBar()->showMessage("Готов к работе");
}

MainWindow::~MainWindow()
{
    if (m_sync) {
        // The socket shutdown can emit logLine. Do not call UI slots during teardown.
        disconnect(m_sync, nullptr, this, nullptr);
        m_sync->stop();
    }
    shutdownImportThread();
    // The SQL model holds a reference to the connection; destroy it first.
    delete m_goalsModel;
    delete m_db;
    delete ui;
}

void MainWindow::addGoal(const QString &title, const QDate &deadline)
{
    Q_ASSERT(listModel != nullptr);
    Q_ASSERT(m_db != nullptr);

    const auto validation = GoalValidator::validateGoal(title, deadline);
    if (!validation.first) {
        QMessageBox::warning(this, tr("Новая цель"), validation.second);
        return;
    }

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
    toast->showMessage(tr("Цель добавлена: %1").arg(title));
}

void MainWindow::reloadGoalsFromDatabase()
{
    Q_ASSERT(listModel != nullptr);
    Q_ASSERT(m_goalsModel != nullptr);

    if (!m_db || !m_goalsModel)
        return;

    // Перед сбросом модели пробуем сохранить буфер таблицы. При ошибке читаем данные после отката.
    QString pendingError;
    if (m_goalsModel->isDirty() && !m_goalsModel->saveChanges(&pendingError)) {
        qWarning() << "[DB] не удалось записать правки перед перечитыванием:"
                   << pendingError;
    }

    QString problem;
    const QList<StoredGoal> goals = m_db->allGoals(&problem);
    if (!problem.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("База данных"), problem);
        return;
    }

    listModel->replaceGoals(goals);

    // Панель таблицы перечитывает базу: она обязана показывать то же, что список.
    m_goalsModel->select();
}

bool MainWindow::saveSnapshot(QString *error)
{
    // Таблица SQLite содержит последние подтверждённые правки, включая изменения из другого окна.
    const auto goals = m_db->allGoals(error);
    return error->isEmpty() && GoalStorage::save(goals, GoalStorage::defaultFilePath(), error);
}

void MainWindow::applyDaysToDeadline(const QString &text)
{
    bool ok = false;
    const int days = text.toInt(&ok);
    if (!ok)
        return;

    ui->dateEditDeadline->setDate(QDate::currentDate().addDays(qBound(0, days, MAX_DEADLINE_OFFSET_DAYS)));
    statusBar()->showMessage(QStringLiteral("Дедлайн: через %1 дн.").arg(days), BRIEF_STATUS_MS);
}

void MainWindow::saveGoals()
{
    qInfo() << "[SAVE] сохранение списка, целей:" << listModel->rowCount();
    busyOverlay->showBusy(QStringLiteral("Сохранение списка целей…"));

    QString problem;
    if (m_goalsModel && m_goalsModel->isDirty()) {
        if (m_goalsModel->saveChanges(&problem))
            reloadGoalsFromDatabase();
    }
    if (!problem.isEmpty() || !saveSnapshot(&problem)) {
        busyOverlay->hideBusy();
        QMessageBox::warning(this,tr("Сохранение"),problem);
        return;
    }
    finishSaving(tr("Цели сохранены"));
}

void MainWindow::finishSaving(const QString &message)
{
    // Небольшая выдержка, чтобы индикатор не мигал на быстрой записи.
    QTimer::singleShot(SAVE_OVERLAY_DELAY_MS, this, [this, message]() {
        busyOverlay->hideBusy();
        statusBar()->showMessage(message, STATUS_MESSAGE_MS);
        toast->showMessage(message);
    });
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
    if (auto *welcome = findChild<QWidget *>(QStringLiteral("startupWelcome"), Qt::FindDirectChildrenOnly))
        welcome->setGeometry(rect());
    emit windowWidthChanged();
    if (busyOverlay && ui->centralwidget)
        busyOverlay->setGeometry(ui->centralwidget->rect());

    // Панель инструментов занимает область слева от рельса, сам рельс остаётся доступным.
    if (m_tools)
        m_tools->setGeometry(ui->centralwidget->rect());
}

void MainWindow::showEvent(QShowEvent *event)
{
    QMainWindow::showEvent(event);

    // Размеры виджетов известны только после показа окна.
    if (m_tools)
        m_tools->setGeometry(ui->centralwidget->rect());

    if (m_fadeInDone)
        return;
    m_fadeInDone = true;

    QTimer::singleShot(0, this, [this] {
        auto *welcome = new StartupWelcome(this);
        welcome->setGeometry(rect());
        welcome->raise();
        welcome->show();
    });
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (m_importWriting) {
        event->ignore();
        statusBar()->showMessage(tr("Дождитесь сохранения импортированных целей"), EXTENDED_STATUS_MS);
        return;
    }
    if (!m_closing && m_sync && m_sync->isRunning()) {
        event->ignore();
        if (m_udpExitPromptOpen)
            return;

        m_udpExitPromptOpen = true;
        auto *prompt = new QMessageBox(QMessageBox::Information, tr("Активный UDP-сеанс"),
            tr("Обмен сообщениями ещё активен. Остановить UDP и закрыть приложение?"),
            QMessageBox::NoButton, this);
        prompt->setAttribute(Qt::WA_DeleteOnClose);
        prompt->setObjectName(QStringLiteral("udpExitPrompt"));
        auto *stopAndExit = prompt->addButton(tr("Остановить UDP и выйти"), QMessageBox::AcceptRole);
        stopAndExit->setObjectName(QStringLiteral("udpStopAndExit"));
        auto *cancel = prompt->addButton(tr("Отмена"), QMessageBox::RejectRole);
        cancel->setObjectName(QStringLiteral("udpCancelExit"));
        prompt->setDefaultButton(cancel);
        prompt->setEscapeButton(cancel);
        connect(prompt, &QMessageBox::finished, this, [this, prompt, stopAndExit] {
            m_udpExitPromptOpen = false;
            if (prompt->clickedButton() == stopAndExit) {
                stopSync();
                close();
            }
        });
        prompt->open();
        return;
    }

    qInfo() << "[UI] закрытие окна, целей в списке:" << listModel->rowCount();
    shutdownImportThread();
    QString problem;
    if (!m_closing && !saveSnapshot(&problem)) qWarning() << problem;

    if (m_closing) {
        event->accept();
        return;
    }
    // normalGeometry хранит размер обычного окна и при закрытии в развёрнутом виде.
    const QSize normalSize = normalGeometry().size();
    if (!normalSize.isEmpty())
        Settings::setWindowSize(normalSize);
    m_closing = true;
    event->ignore();

    auto *animation = new QPropertyAnimation(this, "windowOpacity", this);
    animation->setDuration(WINDOW_CLOSE_FADE_MS);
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
    auto *dialog = new FadeDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowModality(Qt::WindowModal);
    dialog->showAnimated();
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
        // Отмена останавливает разбор. Начатую транзакцию ждём до commit или rollback.
        m_importThread->quit();
        if (m_importWriting) {
            m_importThread->wait();
        } else if (!m_importThread->wait(IMPORT_STOP_TIMEOUT_MS)) {
            qWarning() << "[IMPORT] поток не завершился за" << IMPORT_STOP_TIMEOUT_MS
                       << "мс, применяем terminate";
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
        statusBar()->showMessage(QStringLiteral("Импорт уже выполняется"), STATUS_MESSAGE_MS);
        return;
    }

    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Импорт целей"), QString(),
        QStringLiteral("Текст (*.txt *.csv);;Все файлы (*)"));
    if (path.isEmpty())
        return;

    ensureImportThread();
    m_importer->prepare();
    m_importCanceled = false;
    m_progressBar->setValue(0);
    m_progressBar->show();
    statusBar()->showMessage(QStringLiteral("Импорт: чтение файла…"));
    emit importRequested(path);               // вызов уйдёт в рабочий поток очередью
}

void MainWindow::cancelImport()
{
    if (m_importer && m_progressBar->isVisible() && !m_importWriting) {
        m_importCanceled = true;
        m_importer->cancel();
        statusBar()->showMessage(QStringLiteral("Отменяем импорт…"));
    }
}

void MainWindow::onImportProgress(int percent)
{
    if (m_importCanceled)
        return;
    m_progressBar->setValue(percent);
    statusBar()->showMessage(QStringLiteral("Импорт: %1%").arg(percent));
}

// Фиксируем табличные правки перед фоновой вставкой. Дерево меняется после фиксации пакета.
void MainWindow::onImportFinished(int accepted, int skipped)
{
    if (m_importCanceled) {
        m_progressBar->hide();
        statusBar()->showMessage(tr("Импорт отменён. Данные не изменены."), EXTENDED_STATUS_MS);
        return;
    }
    if (!m_importer || !m_goalsModel) {
        onImportFailed(tr("Импорт не выполнен: база данных недоступна."));
        return;
    }
    QString pendingError;
    if (m_goalsModel->isDirty() && !m_goalsModel->saveChanges(&pendingError)) {
        onImportFailed(pendingError);
        return;
    }

    m_importWriting = true;
    setEnabled(false);
    m_progressBar->setRange(0, 0);
    statusBar()->showMessage(tr("Импорт: запись в базу…"));
    auto *importer = m_importer;
    const auto path = m_db->path();
    // Qt SQL requires each connection to be opened and used in its own thread.
    QMetaObject::invokeMethod(importer, [this, importer, path, accepted, skipped] {
        QList<StoredGoal> goals;
        const auto imported = importer->results();
        goals.reserve(imported.size());
        for (const auto &goal : imported)
            goals.append({goal.title, goal.deadline, {}});

        QString error;
        GoalDatabase writer(QStringLiteral("goal-import-writer"), path);
        const bool saved = writer.open(&error) && (goals.isEmpty() || writer.bulkInsert(goals, &error));
        auto snapshot = saved ? writer.allGoals(&error) : QList<StoredGoal>{};
        QMetaObject::invokeMethod(this, [this, accepted, skipped, saved, error, snapshot = std::move(snapshot)]() mutable {
            m_importWriting = false;
            setEnabled(true);
            m_progressBar->setRange(0, 100);
            m_progressBar->hide();
            if (!saved) {
                onImportFailed(tr("Импорт не выполнен: %1").arg(error));
                return;
            }
            if (!error.isEmpty()) {
                statusBar()->showMessage(tr("Цели записаны, список не удалось обновить: %1").arg(error), EXTENDED_STATUS_MS);
                return;
            }
            listModel->replaceGoals(std::move(snapshot));
            m_goalsModel->select();
            const auto message = tr("Импорт завершён: добавлено %1, пропущено %2").arg(accepted).arg(skipped);
            statusBar()->showMessage(message, EXTENDED_STATUS_MS);
            toast->showMessage(message);
        }, Qt::QueuedConnection);
    }, Qt::QueuedConnection);
}

void MainWindow::onImportFailed(const QString &message)
{
    m_progressBar->hide();
    if (m_importCanceled) {
        statusBar()->showMessage(QStringLiteral("Импорт отменён. Данные не изменены."), EXTENDED_STATUS_MS);
        return;
    }
    qWarning() << "[IMPORT]" << message;
    statusBar()->showMessage(message, EXTENDED_STATUS_MS);
    QMessageBox::warning(this, QStringLiteral("Импорт целей"), message);
}

void MainWindow::newGoalEntry()
{
    AddDialog dialog(this);
    if (dialog.exec() == QDialog::Accepted)
        addGoal(dialog.title(), dialog.deadline());
}

void MainWindow::findGoal()
{
    ui->goalSearch->setFocus();
    ui->goalSearch->selectAll();
}

void MainWindow::filterDatabase(const QString &text)
{
    if (!m_goalsModel)
        return;

    const QString trimmed = text.trimmed();
    QString filter;
    if (!trimmed.isEmpty()) {
        QString safe = trimmed;
        // Символы шаблона LIKE экранируются, иначе «%» вернёт все строки.
        safe.replace(QLatin1Char('\\'), QLatin1String("\\\\"));
        safe.replace(QLatin1Char('%'), QLatin1String("\\%"));
        safe.replace(QLatin1Char('_'), QLatin1String("\\_"));
        safe.replace(QLatin1Char('\''), QLatin1String("''"));
        filter = QStringLiteral("title LIKE '%1%' ESCAPE '\\'").arg(safe);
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

    addGoal(title, QDate::currentDate().addDays(DEFAULT_DEADLINE_OFFSET_DAYS));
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

    // Строки выбраны в отсортированном представлении. Переводим их в индексы исходной модели.
    QList<int> numbers;
    for (const QModelIndex &index : rows)
        numbers << static_cast<const QSortFilterProxyModel *>(index.model())->mapToSource(index).row();
    std::sort(numbers.begin(), numbers.end(), std::greater<int>());
    for (int row : numbers)
        m_goalsModel->removeRow(row);

    // Удаление из модели ещё не изменение базы: сохраняем сразу.
    QString error;
    if (!m_goalsModel->saveChanges(&error)) {
        QMessageBox::warning(this, QStringLiteral("База данных"), error);
        return;
    }

    reloadGoalsFromDatabase();
    toast->showMessage(tr("Удалено целей: %1").arg(numbers.size()));
}

void MainWindow::submitDatabaseChanges()
{
    if (!m_goalsModel)
        return;

    QString error;
    if (!m_goalsModel->saveChanges(&error)) {
        QMessageBox::warning(this, tr("База данных"), tr("Не удалось сохранить: %1").arg(error));
        return;
    }

    // После фиксации правок дерево и таймлайн обновляются из SQLite.
    reloadGoalsFromDatabase();
    statusBar()->showMessage(QStringLiteral("Правки записаны в базу"), STATUS_MESSAGE_MS);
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

    exchangeProject(path, true, true);
}
void MainWindow::setupToolsMenu()
{
    QMenu *menu = menuBar()->addMenu(QStringLiteral("Инструменты"));
    menu->addAction(QStringLiteral("Файлы проекта"), this, [this] { m_tools->openPage(0); });
    auto *sidebar = new QToolBar(tr("Разделы"),this);
    sidebar->setObjectName("navigationSidebar");
    sidebar->setMovable(false);
    sidebar->setFloatable(false);
    sidebar->setToolButtonStyle(Qt::ToolButtonTextOnly);
    addToolBar(Qt::LeftToolBarArea,sidebar);
    for (int page = 1; page <= 3; ++page) {
        const QStringList titles = {tr("База данных"),tr("Сеть"),tr("Праздники")};
        auto *row = new QToolButton(sidebar);
        row->setText(titles.at(page-1));
        row->setCursor(Qt::PointingHandCursor);
        row->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
        sidebar->addWidget(row);
        connect(row,&QToolButton::clicked,this,[this,page]{ m_tools->openPage(page); });
    }
    menu->addSeparator();
    menu->addAction(tr("Очистить список"),ui->btnClear,&QPushButton::click);
}

void MainWindow::setupSyncPanel()
{
    m_sync = new UdpSync(this);
    connect(m_sync, &UdpSync::messageReceived, this, &MainWindow::onSyncMessage);
    connect(m_sync, &UdpSync::peerDiscovered, this, &MainWindow::onPeerDiscovered);
    connect(m_sync, &UdpSync::errorOccurred, this, [this](const QString &message) {
        statusBar()->showMessage(message, EXTENDED_STATUS_MS);
        QMessageBox::warning(this, QStringLiteral("Синхронизация"), message);
    });
    connect(m_sync, &UdpSync::logLine, this, [this](const QString &line) {
        qInfo().noquote() << line;
        statusBar()->showMessage(line, STATUS_MESSAGE_MS);
    });

    auto *panel = new QWidget(m_tools);
    auto *layout = new QVBoxLayout(panel);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(6);

    auto *settingsRow = new QHBoxLayout();
    m_syncName = new QLineEdit(QStringLiteral("Пользователь"), panel);
    m_syncPort = new QSpinBox(panel);
    m_syncPort->setRange(MIN_CHAT_PORT, MAX_CHAT_PORT);
    m_syncPort->setValue(DEFAULT_CHAT_PORT);
    auto *startButton = new QPushButton(QStringLiteral("Запустить"), panel);
    auto *stopButton = new QPushButton(QStringLiteral("Остановить"), panel);
    settingsRow->addWidget(new QLabel(QStringLiteral("Имя:"), panel));
    settingsRow->addWidget(m_syncName, 1);
    settingsRow->addWidget(new QLabel(QStringLiteral("Порт:"), panel));
    settingsRow->addWidget(m_syncPort);
    settingsRow->addWidget(startButton);
    settingsRow->addWidget(stopButton);
    layout->addLayout(settingsRow);

    layout->addWidget(new QLabel(QStringLiteral("Соседи в сети"), panel));
    m_peerList = new QListWidget(panel);
    m_peerList->setMaximumHeight(90);
    layout->addWidget(m_peerList);

    auto *targetRow = new QHBoxLayout();
    m_syncTarget = new QLineEdit(panel);
    m_syncTarget->setPlaceholderText(QStringLiteral("IP адресата"));
    m_syncTargetPort = new QSpinBox(panel);
    m_syncTargetPort->setRange(MIN_CHAT_PORT, MAX_CHAT_PORT);
    m_syncTargetPort->setValue(DEFAULT_PEER_PORT);
    targetRow->addWidget(new QLabel(QStringLiteral("Адресат:"), panel));
    targetRow->addWidget(m_syncTarget, 1);
    targetRow->addWidget(m_syncTargetPort);
    layout->addLayout(targetRow);

    auto *messageRow = new QHBoxLayout();
    m_syncMessage = new QLineEdit(panel);
    m_syncMessage->setPlaceholderText(QStringLiteral("Сообщение"));
    auto *sendButton = new QPushButton(QStringLiteral("Отправить"), panel);
    messageRow->addWidget(m_syncMessage, 1);
    messageRow->addWidget(sendButton);
    layout->addLayout(messageRow);

    auto *fieldsRow = new QHBoxLayout();
    m_incoming = new QPlainTextEdit(panel);
    m_incoming->setReadOnly(true);
    m_incoming->setPlaceholderText(QStringLiteral("Входящие"));
    m_outgoing = new QPlainTextEdit(panel);
    m_outgoing->setReadOnly(true);
    m_outgoing->setPlaceholderText(QStringLiteral("Отправленные"));
    fieldsRow->addWidget(m_incoming);
    fieldsRow->addWidget(m_outgoing);
    layout->addLayout(fieldsRow, 1);

    m_tools->addPage(QStringLiteral("Синхронизация по сети"), panel);

    connect(startButton, &QPushButton::clicked, this, &MainWindow::startSync);
    connect(stopButton, &QPushButton::clicked, this, &MainWindow::stopSync);
    connect(sendButton, &QPushButton::clicked, this, &MainWindow::sendSyncMessage);
    connect(m_syncMessage, &QLineEdit::returnPressed, this, &MainWindow::sendSyncMessage);

    // Имя без посторонних символов, адрес — только цифры и точки.
    m_syncName->setValidator(new QRegularExpressionValidator(
        QRegularExpression(QStringLiteral("[A-Za-zА-Яа-я0-9 _-]{0,%1}").arg(MAX_SYNC_NAME_LENGTH_CHARS)), this));
    m_syncTarget->setValidator(new QRegularExpressionValidator(
        QRegularExpression(QStringLiteral("(\\d{0,3}\\.){0,3}\\d{0,3}")), this));
    m_syncMessage->setMaxLength(MAX_SYNC_MESSAGE_LENGTH_CHARS);
    connect(m_peerList, &QListWidget::itemSelectionChanged, this, [this] {
        const auto items = m_peerList->selectedItems();
        if (items.isEmpty())
            return;
        const QStringList parts = items.first()->data(Qt::UserRole).toString().split(QLatin1Char(':'));
        if (parts.size() == 2) {
            m_syncTarget->setText(parts.at(0));
            m_syncTargetPort->setValue(parts.at(1).toUShort());
        }
    });
}

void MainWindow::startSync()
{
    const QString name = m_syncName->text().trimmed();
    if (name.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("Синхронизация"),
                             QStringLiteral("Укажите имя"));
        return;
    }

    QString problem;
    if (!m_sync->start(name, quint16(m_syncPort->value()), &problem)) {
        statusBar()->showMessage(problem, EXTENDED_STATUS_MS);
        QMessageBox::warning(this, QStringLiteral("Синхронизация"), problem);
        return;
    }
    statusBar()->showMessage(QStringLiteral("Синхронизация запущена на порту %1")
                                 .arg(m_syncPort->value()), NETWORK_STATUS_MS);
}

void MainWindow::stopSync()
{
    qInfo() << "[UDP] остановка синхронизации";
    m_sync->stop();
    m_peerList->clear();
    statusBar()->showMessage(QStringLiteral("Синхронизация остановлена"), STATUS_MESSAGE_MS);
}

void MainWindow::sendSyncMessage()
{
    if (!m_sync->isRunning()) {
        QMessageBox::warning(this, QStringLiteral("Синхронизация"),
                             QStringLiteral("Сначала запустите синхронизацию"));
        return;
    }

    QHostAddress address;
    if (!address.setAddress(m_syncTarget->text().trimmed())) {
        QMessageBox::warning(this, QStringLiteral("Синхронизация"),
                             QStringLiteral("Неверный IP-адрес получателя"));
        return;
    }

    const QString text = m_syncMessage->text();
    QString problem;
    if (!m_sync->sendMessage(address, quint16(m_syncTargetPort->value()), text, &problem)) {
        QMessageBox::warning(this, QStringLiteral("Синхронизация"), problem);
        return;
    }

    m_outgoing->appendPlainText(QStringLiteral("%1 → %2:%3: %4")
        .arg(QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss")),
             address.toString())
        .arg(m_syncTargetPort->value())
        .arg(text));
    m_syncMessage->clear();
}

void MainWindow::onSyncMessage(const QString &from, const QString &text)
{
    m_incoming->appendPlainText(QStringLiteral("%1 ← %2: %3")
        .arg(QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss")), from, text));
    statusBar()->showMessage(QStringLiteral("Сообщение от %1").arg(from), STATUS_MESSAGE_MS);
}

void MainWindow::onPeerDiscovered(const QHostAddress &address, quint16 port, const QString &name)
{
    const QString key = QStringLiteral("%1:%2").arg(address.toString()).arg(port);
    for (int i = 0; i < m_peerList->count(); ++i) {
        if (m_peerList->item(i)->data(Qt::UserRole).toString() == key)
            return;                     // сосед уже в списке
    }

    auto *item = new QListWidgetItem(QStringLiteral("%1 — %2").arg(name, key), m_peerList);
    item->setData(Qt::UserRole, key);
}

void MainWindow::setupHolidayPanel()
{
    m_holidays = new HolidayClient(this);
    connect(m_holidays, &HolidayClient::dataReceived, this, &MainWindow::onHolidaysReceived);
    connect(m_holidays, &HolidayClient::errorOccurred, this, &MainWindow::onHolidaysFailed);
    connect(m_holidays, &HolidayClient::logLine, this, [this](const QString &line) {
        qInfo().noquote() << line;
        statusBar()->showMessage(line, STATUS_MESSAGE_MS);
    });

    auto *panel = new QWidget(m_tools);
    auto *layout = new QVBoxLayout(panel);
    layout->setContentsMargins(0, 0, 0, 0);

    auto *caption = new QLabel(tr("Праздники России"), panel);
    caption->setObjectName("holidayTitle");
    layout->addWidget(caption);
    m_holidayView = new QTableWidget(0, 2, panel);
    m_holidayView->setObjectName("holidayCalendar");
    m_holidayView->setHorizontalHeaderLabels({tr("ДАТА"), tr("ПРАЗДНИК")});
    m_holidayView->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_holidayView->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_holidayView->verticalHeader()->hide();
    m_holidayView->verticalHeader()->setDefaultSectionSize(46);
    m_holidayView->setAlternatingRowColors(true);
    m_holidayView->setShowGrid(false);
    m_holidayView->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_holidayView->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_holidayView->setWordWrap(true);
    layout->addWidget(m_holidayView, 1);

    m_holidaySource = new QLabel(QStringLiteral("Данные не загружены"), panel);
    m_holidaySource->setWordWrap(true);
    layout->addWidget(m_holidaySource);

    auto *refresh = new QPushButton(QStringLiteral("Обновить"), panel);
    layout->addWidget(refresh);

    m_tools->addPage(QStringLiteral("Ближайшие праздники"), panel);

    connect(refresh, &QPushButton::clicked, this, &MainWindow::refreshHolidays);
}

void MainWindow::refreshHolidays()
{
    // Свежий кэш (моложе часа) не требует сети.
    QJsonObject cached;
    QDateTime savedAt;
    QString cacheProblem;
    if (m_holidays->loadCached(&cached, &savedAt, &cacheProblem) && savedAt.isValid()
        && savedAt.secsTo(QDateTime::currentDateTime()) < HOLIDAY_CACHE_MAX_AGE_SECONDS) {
        displayHolidays(cached, true);
        statusBar()->showMessage(QStringLiteral("Кэш моложе часа, запрос не нужен"), NETWORK_STATUS_MS);
        return;
    }

    m_holidaySource->setText(QStringLiteral("Запрос к сервису…"));
    m_holidays->requestHolidays();
}

void MainWindow::displayHolidays(const QJsonObject &payload, bool fromCache)
{
    const QJsonArray items = payload.value(QStringLiteral("items")).toArray();
    m_holidayView->setRowCount(items.size());
    const QLocale russian(QLocale::Russian, QLocale::Russia);
    for (int row = 0; row < items.size(); ++row) {
        const auto item = items.at(row).toObject();
        const auto date = QDate::fromString(item.value("date").toString(), Qt::ISODate);
        auto *day = new QTableWidgetItem(russian.toString(date, QStringLiteral("dd MMM yyyy")));
        auto font = day->font();
        font.setBold(true);
        day->setFont(font);
        auto *name = new QTableWidgetItem(item.value("name").toString());
        name->setToolTip(name->text());
        m_holidayView->setItem(row, 0, day);
        m_holidayView->setItem(row, 1, name);
    }

    const QString fetched = QDateTime::fromString(
                                payload.value(QStringLiteral("fetchedAt")).toString(),
                                Qt::ISODate)
                                .toString(QStringLiteral("dd.MM.yyyy HH:mm"));
    m_holidaySource->setText(fromCache
        ? tr("Nager.Date · кэш от %1 · %2 дат").arg(fetched).arg(items.size())
        : tr("Nager.Date · обновлено %1 · %2 дат").arg(fetched).arg(items.size()));
}

void MainWindow::onHolidaysReceived(const QJsonObject &payload, bool fromCache)
{
    displayHolidays(payload, fromCache);
    statusBar()->showMessage(fromCache ? QStringLiteral("Праздники из кэша")
                                       : QStringLiteral("Праздники получены"),
                             STATUS_MESSAGE_MS);
}

void MainWindow::onHolidaysFailed(const QString &message)
{
    qWarning() << "[HTTP]" << message;

    // Сеть недоступна: показываем сохранённый ответ с пометкой «из кэша».
    QJsonObject cached;
    QDateTime savedAt;
    QString cacheProblem;
    if (m_holidays->loadCached(&cached, &savedAt, &cacheProblem)) {
        displayHolidays(cached, true);
        statusBar()->showMessage(QStringLiteral("%1. Показаны данные из кэша").arg(message), EXTENDED_STATUS_MS);
        return;
    }

    m_holidaySource->setText(QStringLiteral("Ошибка: %1").arg(message));
    statusBar()->showMessage(message, EXTENDED_STATUS_MS);
    QMessageBox::warning(this, QStringLiteral("Праздники"), message);
}

QList<StoredGoal> MainWindow::currentGoals() const
{
    return listModel->goals();
}

// Разбор и запись идут последовательно в рабочем потоке. Модель и диалоги
// принадлежат главному потоку, соединение SQLite создаётся внутри рабочего.
// До согласия на замену файл только разбирается. При отказе или ошибке база не меняется.
void MainWindow::exchangeProject(const QString &path, bool json, bool importing)
{
    if (!m_db || m_importWriting || m_progressBar->isVisible())
        return;
    if (importing && m_goalsModel->isDirty()) {
        QMessageBox::information(this, tr("Импорт проекта"), tr("Сначала сохраните правки в таблице базы данных."));
        return;
    }
    ensureImportThread();
    m_importWriting = true;
    setEnabled(false);
    statusBar()->showMessage(importing ? tr("Чтение проекта…") : tr("Запись проекта…"));
    const auto snapshot = importing ? QList<StoredGoal>() : currentGoals();
    const QString databasePath = m_db->path();
    const auto finish = [this](const QString &error, const QString &message) {
        m_importWriting = false;
        setEnabled(true);
        statusBar()->showMessage(message, EXTENDED_STATUS_MS);
        if (!error.isEmpty())
            QMessageBox::warning(this, tr("Обмен проектом"), error);
    };
    QMetaObject::invokeMethod(m_importer, [=] {
        QList<StoredGoal> goals;
        IoResult result;
        if (importing)
            result = json ? ProjectIO::importJson(path, &goals) : ProjectIO::importXml(path, &goals);
        else
            result = json ? ProjectIO::exportJson(snapshot, path) : ProjectIO::exportXml(snapshot, path);
        QMetaObject::invokeMethod(this, [=] {
            if (!result.ok || !importing) {
                finish(result.error, result.ok ? tr("Записано байт: %1").arg(result.bytes) : QString());
                return;
            }
            setEnabled(true);
            if (QMessageBox::question(this, tr("Импорт проекта"),
                    tr("Заменить текущие цели (%1) данными файла (%2)?")
                        .arg(listModel->rowCount()).arg(goals.size())) != QMessageBox::Yes) {
                finish({}, tr("Импорт отменён"));
                return;
            }
            setEnabled(false);
            QMetaObject::invokeMethod(m_importer, [=] {
                QString error;
                GoalDatabase writer(QStringLiteral("project-exchange-writer"), databasePath);
                const bool ok = writer.open(&error) && writer.replaceAll(goals, &error);
                QMetaObject::invokeMethod(this, [=] {
                    if (ok)
                        reloadGoalsFromDatabase();
                    finish(error, ok ? tr("Загружено целей: %1").arg(goals.size()) : QString());
                }, Qt::QueuedConnection);
            }, Qt::QueuedConnection);
        }, Qt::QueuedConnection);
    }, Qt::QueuedConnection);
}

void MainWindow::exportProjectJson()
{
    qInfo() << "[EXPORT] JSON";
    const QString suggested = ProjectIO::defaultDirectory() + QStringLiteral("/goals-export.json");
    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("Экспорт проекта в JSON"), suggested,
        QStringLiteral("JSON (*.json)"));
    if (path.isEmpty())
        return;
    exchangeProject(path, true, false);
}

void MainWindow::importProjectJson()
{
    qInfo() << "[IMPORT] JSON";
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Импорт проекта из JSON"), ProjectIO::defaultDirectory(),
        QStringLiteral("JSON (*.json);;Все файлы (*)"));
    if (path.isEmpty())
        return;
    exchangeProject(path, true, true);
}

void MainWindow::exportProjectXml()
{
    qInfo() << "[EXPORT] XML";
    const QString suggested = ProjectIO::defaultDirectory() + QStringLiteral("/goals-export.xml");
    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("Экспорт проекта в XML"), suggested,
        QStringLiteral("XML (*.xml)"));
    if (path.isEmpty())
        return;
    exchangeProject(path, false, false);
}

void MainWindow::importProjectXml()
{
    qInfo() << "[IMPORT] XML";
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Импорт проекта из XML"), ProjectIO::defaultDirectory(),
        QStringLiteral("XML (*.xml);;Все файлы (*)"));
    if (path.isEmpty())
        return;
    exchangeProject(path, false, true);
}

void MainWindow::compareFormats()
{
    qInfo() << "[COMPARE] JSON и XML";
    const QList<StoredGoal> goals = currentGoals();
    if (goals.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("Сравнение форматов"),
                                 QStringLiteral("Список целей пуст"));
        return;
    }

    const QString directory = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(directory);
    const QString jsonPath = QDir(directory).filePath(QStringLiteral("compare.json"));
    const QString xmlPath = QDir(directory).filePath(QStringLiteral("compare.xml"));

    const IoResult jsonWrite = ProjectIO::exportJson(goals, jsonPath);
    const IoResult xmlWrite = ProjectIO::exportXml(goals, xmlPath);
    if (!jsonWrite.ok || !xmlWrite.ok) {
        QMessageBox::warning(this, QStringLiteral("Сравнение форматов"),
                             jsonWrite.ok ? xmlWrite.error : jsonWrite.error);
        return;
    }

    QList<StoredGoal> ignored;
    const IoResult jsonRead = ProjectIO::importJson(jsonPath, &ignored);
    const IoResult xmlRead = ProjectIO::importXml(xmlPath, &ignored);

    const double ratio = jsonWrite.bytes > 0
        ? double(xmlWrite.bytes) / double(jsonWrite.bytes)
        : 0.0;

    const QString report = QStringLiteral(
        "Целей: %1\n\n"
        "JSON: %2 байт, запись %3 мс, чтение %4 мс\n"
        "XML:  %5 байт, запись %6 мс, чтение %7 мс\n\n"
        "XML больше JSON в %8 раза.\n\n"
        "JSON компактнее и ближе к структурам данных, XML подробнее и лучше проверяется схемой.")
        .arg(goals.size())
        .arg(jsonWrite.bytes).arg(jsonWrite.milliseconds).arg(jsonRead.milliseconds)
        .arg(xmlWrite.bytes).arg(xmlWrite.milliseconds).arg(xmlRead.milliseconds)
        .arg(QString::number(ratio, 'f', 2));

    QMessageBox::information(this, QStringLiteral("Сравнение JSON и XML"), report);
}

void MainWindow::saveData()
{
    QString problem;
    if (saveSnapshot(&problem))
        statusBar()->showMessage(tr("Данные автосохранены"), BRIEF_STATUS_MS);
    else {
        qWarning() << problem;
        statusBar()->showMessage(problem, EXTENDED_STATUS_MS);
    }
}
