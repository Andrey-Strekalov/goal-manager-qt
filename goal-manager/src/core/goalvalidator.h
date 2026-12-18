#pragma once
#include <QString>
#include <QDate>
#include <QPair>

// Проверяет название, срок и прогресс цели.
class GoalValidator {
public:
    // Возвращает true (успех) или false + текст ошибки
    static QPair<bool, QString> validateGoal(const QString& title, const QDate& deadline,
                                               bool allowPastDeadline = false);
    static QPair<bool, QString> validateProgress(int progress);
};