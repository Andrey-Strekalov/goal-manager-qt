#pragma once

#include <QString>
#include <QFile>
#include <QPalette>

inline QPalette appPalette(bool dark)
{
    QPalette p;
    const QColor text(dark ? "#EAF1FA" : "#192C47");
    const QColor surface(dark ? "#1C293B" : "#FFFFFF");
    const QColor muted(dark ? "#B3C1D3" : "#52677E");
    for (auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText,
                      QPalette::ToolTipText, QPalette::HighlightedText})
        p.setColor(role,text);
    for (auto role : {QPalette::Base,QPalette::Window,QPalette::ToolTipBase})
        p.setColor(role,surface);
    p.setColor(QPalette::Button,dark ? QColor("#263D5D") : QColor("#EEF3FA"));
    p.setColor(QPalette::AlternateBase,dark ? QColor("#243246") : QColor("#F2F5FA"));
    p.setColor(QPalette::Highlight,dark ? QColor("#304F79") : QColor("#D9E7FF"));
    p.setColor(QPalette::PlaceholderText,muted);
    for (auto role : {QPalette::WindowText,QPalette::Text,QPalette::ButtonText})
        p.setColor(QPalette::Disabled,role,muted);
    return p;
}

// Светлая тема: карточки со скруглением, мягкие разделители, один акцентный цвет.
inline QString appStyleSheet(bool dark = false)
{
    const auto readStyle = [](const QString &path) {
        QFile file(path);
        return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
    };
    QString sheet = readStyle(QStringLiteral(":/themes/light.qss"));
    if (dark) {
        sheet.replace("#FFFFFF", "#1C293B", Qt::CaseInsensitive);
        sheet.replace("#F2F5FA", "#141D2B");
        sheet.replace("#192C47", "#EAF1FA");
        sheet.replace("#E8F0FE", "#263D5D");
        sheet += readStyle(QStringLiteral(":/themes/dark.qss"));
    }
    sheet += readStyle(QStringLiteral(":/themes/common.qss"))
.arg(dark ? "#1C293B" : "#FFFFFF",dark ? "#EAF1FA" : "#192C47",
        dark ? "#243246" : "#EEF3FA",dark ? "#465972" : "#C6D3E5",
        dark ? "#304F79" : "#D9E7FF",dark ? "#B3C1D3" : "#52677E");
    return sheet;
}
