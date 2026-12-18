#pragma once
#include <QDate>
#include "goal.h"

// Вычисляет прогресс и определяет просроченные цели.
class GoalCalculator {
public:
    // Высчитывает процент выполнения на основе шагов (от 0 до 100)
    static int calculateProgress(const Goal& goal);
    static int calculateProgress(qsizetype completed, qsizetype total);

    // Сколько дней осталось до дедлайна (если отрицательное - значит просрочено)
    static int daysUntilDeadline(const QDate& deadline);

    // Просрочена ли цель
    static bool isOverdue(const QDate& deadline);
};