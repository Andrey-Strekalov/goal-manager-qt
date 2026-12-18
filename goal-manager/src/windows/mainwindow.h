#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QTimer>
#include <QDate>
#include <QHostAddress>
class ItemModel;
#include "../core/itemdelegate.h"

struct StoredGoal;

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

class GoalTimelineWidget;
class NumericFilter;
class HoverFilter;
class BusyOverlay;
class ToastNotification;
class GoalImporter;
class GoalDatabase;
class UdpSync;
class HolidayClient;
class ToolsPanel;
class QProgressBar;
class QThread;
class QSqlTableModel;
class QLineEdit;
class QLabel;
class QListWidget;
class QSpinBox;
class QPlainTextEdit;
class QTableWidget;

// Связывает команды интерфейса с моделью целей и хранилищем.
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

signals:
    void windowWidthChanged();
    // Запуск разбора уходит в рабочий поток через очередь событий.
    void importRequested(const QString &path);

protected:
    void resizeEvent(QResizeEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void closeEvent(QCloseEvent *event) override;

private slots:
    void saveData();
    void saveGoals();
    void newGoalEntry();
    void findGoal();
    void showAbout();

    void importGoals();
    void cancelImport();
    void onImportProgress(int percent);
    void onImportFinished(int accepted, int skipped);
    void onImportFailed(const QString &message);

    void filterDatabase(const QString &text);
    void addDatabaseRow();
    void removeDatabaseRows();
    void submitDatabaseChanges();
    void importDatabaseFromJson();

    void startSync();
    void stopSync();
    void sendSyncMessage();
    void onSyncMessage(const QString &from, const QString &text);
    void onPeerDiscovered(const QHostAddress &address, quint16 port, const QString &name);

    void refreshHolidays();
    void onHolidaysReceived(const QJsonObject &payload, bool fromCache);
    void onHolidaysFailed(const QString &message);

    void exportProjectJson();
    void importProjectJson();
    void exportProjectXml();
    void importProjectXml();
    void exchangeProject(const QString &path, bool json, bool importing);
    void compareFormats();

private:
    void addGoal(const QString &title, const QDate &deadline);
    void applyDaysToDeadline(const QString &text);
    void finishSaving(const QString &message);
    void reloadGoalsFromDatabase();
    bool saveSnapshot(QString *error);
    void ensureImportThread();
    void shutdownImportThread();
    void setupToolsMenu();
    void setupSyncPanel();
    void setupHolidayPanel();
    void displayHolidays(const QJsonObject &payload, bool fromCache);
    QList<StoredGoal> currentGoals() const;

    Ui::MainWindow *ui;
    QTimer *autoSaveTimer;
    ItemModel *listModel;
    GoalTimelineWidget *timeline;
    NumericFilter *numericFilter;
    HoverFilter *hoverFilter;
    BusyOverlay *busyOverlay;
    ToastNotification *toast;

    QThread *m_importThread = nullptr;
    GoalImporter *m_importer = nullptr;
    bool m_importCanceled = false;
    bool m_importWriting = false;
    QProgressBar *m_progressBar = nullptr;

    GoalDatabase *m_db = nullptr;
    QSqlTableModel *m_goalsModel = nullptr;
    QLineEdit *m_dbSearch = nullptr;
    class QTableView *m_dbView = nullptr;

    UdpSync *m_sync = nullptr;
    QLineEdit *m_syncName = nullptr;
    QSpinBox *m_syncPort = nullptr;
    QLineEdit *m_syncTarget = nullptr;
    QSpinBox *m_syncTargetPort = nullptr;
    QLineEdit *m_syncMessage = nullptr;
    QListWidget *m_peerList = nullptr;
    QPlainTextEdit *m_incoming = nullptr;
    QPlainTextEdit *m_outgoing = nullptr;

    HolidayClient *m_holidays = nullptr;
    QTableWidget *m_holidayView = nullptr;
    QLabel *m_holidaySource = nullptr;

    ToolsPanel *m_tools = nullptr;

    bool m_fadeInDone = false;
    bool m_closing = false;
    bool m_udpExitPromptOpen = false;
};

#endif // MAINWINDOW_H
