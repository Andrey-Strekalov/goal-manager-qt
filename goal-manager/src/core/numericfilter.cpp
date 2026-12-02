#include "numericfilter.h"

#include <QClipboard>
#include <QEvent>
#include <QGuiApplication>
#include <QKeyEvent>

NumericFilter::NumericFilter(QObject *parent)
    : QObject(parent)
{
}

bool NumericFilter::isDigitsOnly(const QString &s)
{
    if (s.isEmpty())
        return false;
    for (const QChar &c : s) {
        if (!c.isDigit())
            return false;
    }
    return true;
}

bool NumericFilter::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() != QEvent::KeyPress)
        return QObject::eventFilter(watched, event);

    auto *ke = static_cast<QKeyEvent *>(event);
    const int key = ke->key();
    const Qt::KeyboardModifiers mods = ke->modifiers();
    const QString text = ke->text();

    // Служебные клавиши пропускаем по коду: у них text() пуст, и проверка
    // «только цифры» заблокировала бы Backspace, стрелки и Tab.
    switch (key) {
    case Qt::Key_Backspace:
    case Qt::Key_Delete:
    case Qt::Key_Left:
    case Qt::Key_Right:
    case Qt::Key_Home:
    case Qt::Key_End:
    case Qt::Key_Tab:
    case Qt::Key_Backtab:
    case Qt::Key_Return:
    case Qt::Key_Enter:
    case Qt::Key_Escape:
        return false;
    default:
        break;
    }

    // Ctrl-комбинации не ломаем; вставку проверяем по буферу обмена.
    if (mods & Qt::ControlModifier) {
        if (key == Qt::Key_V) {
            const QString clip = QGuiApplication::clipboard()->text();
            if (clip.isEmpty() || isDigitsOnly(clip))
                return false;
            emit inputBlocked(QStringLiteral("вставка из буфера: «%1»").arg(clip));
            return true;
        }
        return false;
    }

    if ((mods & Qt::ShiftModifier) && key == Qt::Key_Insert) {
        const QString clip = QGuiApplication::clipboard()->text();
        if (clip.isEmpty() || isDigitsOnly(clip))
            return false;
        emit inputBlocked(QStringLiteral("вставка Shift+Insert: «%1»").arg(clip));
        return true;
    }

    if (isDigitsOnly(text))
        return false;

    emit inputBlocked(text.isEmpty() ? QStringLiteral("клавиша код %1").arg(key)
                                     : QStringLiteral("символ «%1»").arg(text));
    return true;
}
