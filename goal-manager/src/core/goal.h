#pragma once
#include <QString>
#include <QDate>
#include <QList>
#include "step.h"

// Цель со сроком и упорядоченным списком шагов.
struct Goal {
    int id;
    QString title;
    QString description;
    QDate deadline;
    QList<Step> steps;
};