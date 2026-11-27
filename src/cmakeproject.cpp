#include "cmakeproject.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QStringList>

namespace {
QString message(const char *text) {
    return QCoreApplication::translate("CMakeProject", text);
}

QJsonObject readObject(const QDir &folder, const QString &name) {
    if (name.isEmpty() || QFileInfo(name).fileName() != name) return {};
    QFile file(folder.filePath(name));
    if (!file.open(QIODevice::ReadOnly)) return {};
    return QJsonDocument::fromJson(file.readAll()).object();
}
} // namespace

namespace CMakeProject {
QString buildDirectory(const QString &projectPath) {
    return QDir(projectPath).filePath(QStringLiteral(".bond-build"));
}

QString create(const QString &parentPath, const QString &name, QString &error) {
    error.clear();
    static const QRegularExpression validName(QStringLiteral("\\A[A-Za-z_][A-Za-z0-9_-]{0,63}\\z"));
    if (!validName.match(name).hasMatch()) {
        error = message("Use 1–64 letters, digits, underscores or hyphens. Start with a letter or underscore.");
        return {};
    }
    const QDir parent(parentPath);
    if (!parent.mkdir(name)) {
        error = message("Could not create %1. Choose a writable parent folder and a new project name.")
                    .arg(QDir::toNativeSeparators(parent.filePath(name)));
        return {};
    }
    const QDir project(parent.absoluteFilePath(name));
    const QMap<QString, QByteArray> files = {
        {QStringLiteral("CMakeLists.txt"), "cmake_minimum_required(VERSION 3.21)\nproject(" + name.toUtf8() +
            " LANGUAGES CXX)\n\nadd_executable(app_${PROJECT_NAME} main.cpp greeting.cpp)\n"
            "target_compile_features(app_${PROJECT_NAME} PRIVATE cxx_std_17)\n"},
        {QStringLiteral("main.cpp"), "#include <iostream>\n#include \"greeting.h\"\n\nint main() {\n"
            "    std::cout << greeting() << '\\n';\n    return 0;\n}\n"},
        {QStringLiteral("greeting.h"), "#pragma once\n\nconst char* greeting();\n"},
        {QStringLiteral("greeting.cpp"), "#include \"greeting.h\"\n\nconst char* greeting() {\n"
            "    return \"Hello from a Bond CMake project!\";\n}\n"},
        {QStringLiteral(".gitignore"), "/.bond-build/\n"},
    };
    QStringList written;
    for (auto it = files.cbegin(); it != files.cend(); ++it) {
        QFile file(project.filePath(it.key()));
        if (file.open(QIODevice::WriteOnly | QIODevice::NewOnly)) {
            written.append(it.key());
            if (file.write(it.value()) == it.value().size() && file.flush()) continue;
        }
        error = message("Could not write %1: %2").arg(it.key(), file.errorString());
        file.close();
        for (const auto &path : written) QFile::remove(project.filePath(path));
        parent.rmdir(name);
        return {};
    }
    return project.absolutePath();
}

bool prepareQuery(const QString &buildPath, QString &error) {
    error.clear();
    const QDir build(buildPath);
    const auto query = build.filePath(QStringLiteral(".cmake/api/v1/query"));
    if (!QDir().mkpath(query)) {
        error = message("Could not create the CMake query folder: %1").arg(QDir::toNativeSeparators(query));
        return false;
    }
    QFile request(QDir(query).filePath(QStringLiteral("codemodel-v2")));
    if (!request.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        error = message("Could not request the CMake project model: %1").arg(request.errorString());
        return false;
    }
    return true;
}

QMap<QString, QString> executableTargets(const QString &buildPath, QString &error) {
    error.clear();
    const QDir build(buildPath);
    const QDir reply(build.filePath(QStringLiteral(".cmake/api/v1/reply")));
    const auto indexes = reply.entryList({QStringLiteral("index-*.json")}, QDir::Files, QDir::Name | QDir::Reversed);
    const auto index = indexes.isEmpty() ? QJsonObject{} : readObject(reply, indexes.first());
    const auto modelName = index.value(QStringLiteral("reply")).toObject().value(QStringLiteral("codemodel-v2"))
                               .toObject().value(QStringLiteral("jsonFile")).toString();
    const auto configurations = readObject(reply, modelName).value(QStringLiteral("configurations")).toArray();
    if (configurations.isEmpty()) {
        error = message("CMake did not provide a readable project model.");
        return {};
    }
    QMap<QString, QString> result;
    const auto config = configurations.first().toObject(); // Bond uses the single-config Ninja generator.
    for (const auto &entry : config.value(QStringLiteral("targets")).toArray()) {
        const auto model = readObject(reply, entry.toObject().value(QStringLiteral("jsonFile")).toString());
        if (model.value(QStringLiteral("type")).toString() != u"EXECUTABLE") continue;
        const auto name = model.value(QStringLiteral("name")).toString();
        const auto artifacts = model.value(QStringLiteral("artifacts")).toArray();
        // CMake lists the main runtime artifact first; later entries may be import libraries or PDBs.
        const auto path = artifacts.isEmpty() ? QString() : artifacts.first().toObject().value(QStringLiteral("path")).toString();
        if (!name.isEmpty() && !path.isEmpty()) result.insert(name, build.absoluteFilePath(path));
    }
    if (result.isEmpty()) error = message("This CMake project has no runnable executable target.");
    return result;
}
} // namespace CMakeProject
