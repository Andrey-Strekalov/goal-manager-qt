#pragma once

#include <QSettings>
#include <QSize>

namespace Settings {
inline QSize windowSize()
{
    return QSettings(QSettings::IniFormat, QSettings::UserScope, "GoalManager", "GoalManager")
        .value("normalWindowSize").toSize();
}
inline void setWindowSize(const QSize &size)
{
    QSettings(QSettings::IniFormat, QSettings::UserScope, "GoalManager", "GoalManager")
        .setValue("normalWindowSize", size);
}
inline bool darkTheme()
{
    return QSettings(QSettings::defaultFormat(), QSettings::UserScope, "GoalManager", "GoalManager")
        .value("dark", false).toBool();
}
inline void setDarkTheme(bool enabled)
{
    QSettings(QSettings::defaultFormat(), QSettings::UserScope, "GoalManager", "GoalManager")
        .setValue("dark", enabled);
}
}
