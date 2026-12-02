#pragma once

#include <QObject>

// Пропускает только цифры: блокирует ввод букв и знаков на уровне событий,
// до того как они попадут в поле.
class NumericFilter : public QObject
{
    Q_OBJECT

public:
    explicit NumericFilter(QObject *parent = nullptr);

    bool eventFilter(QObject *watched, QEvent *event) override;

signals:
    void inputBlocked(const QString &reason);

private:
    static bool isDigitsOnly(const QString &s);
};
