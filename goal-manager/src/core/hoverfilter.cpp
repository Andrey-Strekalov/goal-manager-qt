#include "hoverfilter.h"

#include <QEvent>
#include <QMouseEvent>
#include <QWidget>

HoverFilter::HoverFilter(QObject *parent)
    : QObject(parent)
{
}

void HoverFilter::setHighlighted(QWidget *widget, bool highlighted)
{
    if (!widget)
        return;

    widget->setStyleSheet(highlighted
                              ? QStringLiteral("border: 2px solid palette(highlight);")
                              : QString());
}

bool HoverFilter::eventFilter(QObject *watched, QEvent *event)
{
    auto *widget = qobject_cast<QWidget *>(watched);
    if (!widget)
        return QObject::eventFilter(watched, event);

    switch (event->type()) {
    case QEvent::Enter:
        setHighlighted(widget, true);
        break;
    case QEvent::Leave:
        setHighlighted(widget, false);
        break;
    case QEvent::MouseButtonPress: {
        auto *me = static_cast<QMouseEvent *>(event);
        emit fieldClicked(widget->objectName(), me->position().toPoint());
        break;
    }
    default:
        break;
    }

    // Событие не съедаем: каретка, выделение и контекстное меню работают как обычно.
    return QObject::eventFilter(watched, event);
}
