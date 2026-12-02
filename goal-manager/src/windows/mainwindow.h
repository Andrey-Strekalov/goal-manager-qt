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

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    void saveData();

private:
    void addGoal(const QString &title, const QDate &deadline);

    Ui::MainWindow *ui;
    QTimer *autoSaveTimer;
    QStandardItemModel *listModel;
    ItemDelegate *itemDelegate;
    GoalTimelineWidget *timeline;
};

#endif // MAINWINDOW_H
