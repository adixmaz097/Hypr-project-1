#pragma once

#include <QMap>
#include <QString>

namespace CMakeProject {
QString buildDirectory(const QString &projectPath);
QString create(const QString &parentPath, const QString &name, QString &error);
bool prepareQuery(const QString &buildPath, QString &error);
QMap<QString, QString> executableTargets(const QString &buildPath, QString &error);
} // namespace CMakeProject
