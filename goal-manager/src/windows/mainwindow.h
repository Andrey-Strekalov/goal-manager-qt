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

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    void saveData();
    void saveGoals();
    void newGoalEntry();
    void findGoal();

private:
    void addGoal(const QString &title, const QDate &deadline);
    void applyDaysToDeadline(const QString &text);

    Ui::MainWindow *ui;
    QTimer *autoSaveTimer;
    QStandardItemModel *listModel;
    ItemDelegate *itemDelegate;
    GoalTimelineWidget *timeline;
    NumericFilter *numericFilter;
    HoverFilter *hoverFilter;
};

#endif // MAINWINDOW_H
