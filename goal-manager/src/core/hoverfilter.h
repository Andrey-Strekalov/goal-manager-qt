#pragma once

#include <QObject>
#include <QPoint>
#include <QString>

class QWidget;

// Реакция на мышь и наведение: подсвечивает поле, пока курсор над ним,
// и сообщает о клике, не перехватывая само событие.
class HoverFilter : public QObject
{
    Q_OBJECT

public:
    explicit HoverFilter(QObject *parent = nullptr);

    bool eventFilter(QObject *watched, QEvent *event) override;

signals:
    void fieldClicked(const QString &name, const QPoint &position);

private:
    static void setHighlighted(QWidget *widget, bool highlighted);
};
