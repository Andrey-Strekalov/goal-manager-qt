#include "goalcalculator.h"

int GoalCalculator::calculateProgress(const Goal& goal) {
    qsizetype completed = 0;
    for (const Step& step : goal.steps)
        completed += step.isCompleted;
    return calculateProgress(completed, goal.steps.size());
}

int GoalCalculator::calculateProgress(qsizetype completed, qsizetype total) {
    if (total <= 0 || completed <= 0)
        return 0;
    if (completed >= total)
        return 100;
    return static_cast<int>((100.0 * completed) / total);
}

int GoalCalculator::daysUntilDeadline(const QDate& deadline) {
    return QDate::currentDate().daysTo(deadline);
}

bool GoalCalculator::isOverdue(const QDate& deadline) {
    return daysUntilDeadline(deadline) < 0;
}