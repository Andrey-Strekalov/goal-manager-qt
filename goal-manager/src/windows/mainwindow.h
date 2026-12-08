#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QTimer>
#include <QDate>
#include <QStandardItemModel>
#include "../core/itemdelegate.h"

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

class GoalTimelineWidget;
class NumericFilter;
class HoverFilter;
class BusyOverlay;
class ToastNotification;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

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

private:
    void addGoal(const QString &title, const QDate &deadline);
    void applyDaysToDeadline(const QString &text);
    void finishSaving(const QString &message);

    Ui::MainWindow *ui;
    QTimer *autoSaveTimer;
    QStandardItemModel *listModel;
    ItemDelegate *itemDelegate;
    GoalTimelineWidget *timeline;
    NumericFilter *numericFilter;
    HoverFilter *hoverFilter;
    BusyOverlay *busyOverlay;
    ToastNotification *toast;
    bool m_fadeInDone = false;
    bool m_closing = false;
};

#endif // MAINWINDOW_H
