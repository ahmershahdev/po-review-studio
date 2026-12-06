#pragma once

#include <QStringList>
#include <QTextStream>

int runCli(const QStringList &arguments, QTextStream &out, QTextStream &err);
