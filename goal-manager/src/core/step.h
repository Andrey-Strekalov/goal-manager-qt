#pragma once
#include <QString>

// Шаг цели с отметкой о выполнении.
struct Step {
    int id;
    QString title;
    bool isCompleted;
};