#include "project_build.h"
#include "game_module.h"
#include "panels/console_panel.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcessEnvironment>
#include <QStandardPaths>

namespace {
QDateTime modified(const QString& path) {
    const QFileInfo f(path);
    return f.exists() ? f.lastModified() : QDateTime();
}

LogLevel levelOf(const QString& line) {
    if (line.contains("error:") || line.startsWith("FAILED:") || line.startsWith("CMake Error")) return LogLevel::Error;
    if (line.contains("warning:") || line.startsWith("CMake Warning")) return LogLevel::Warning;
    return LogLevel::Info;
}

QString define(const char* value) { return QString::fromUtf8(value); }

// sdk installé à côté de l'éditeur (release), sinon celui du build du moteur (dev)
QString sdkDir() {
    const QString installed = QDir(QCoreApplication::applicationDirPath()).absoluteFilePath("../lib/cmake/AngeVault");
    if (QFileInfo::exists(installed + "/AngeVaultConfig.cmake")) return QDir::cleanPath(installed);
#ifdef AV_SDK_DIR
    return define(AV_SDK_DIR);
#else
    return {};
#endif
}

#ifdef Q_OS_WIN
const QString kExe = ".exe";
#else
const QString kExe;
#endif

// outil livré avec l'éditeur (release windows : tools/cmake, tools/ninja, tools/mingw)
QString bundled(const QString& rel) {
    const QString path = QDir(QCoreApplication::applicationDirPath()).absoluteFilePath("../tools/" + rel);
    return QFileInfo::exists(path) ? QDir::cleanPath(path) : QString();
}

// livré, sinon celui qui a compilé le moteur, sinon celui du PATH
QString tool(const QString& rel, const QString& built, const QString& name) {
    if (const QString b = bundled(rel + kExe); !b.isEmpty()) return b;
    if (!built.isEmpty() && QFileInfo::exists(built)) return built;
    return name.isEmpty() ? QString() : QStandardPaths::findExecutable(name);
}

QString cmakeProgram() {
#ifdef AV_CMAKE
    return tool("cmake/bin/cmake", define(AV_CMAKE), "cmake");
#else
    return tool("cmake/bin/cmake", {}, "cmake");
#endif
}

QString makeProgram() {
#ifdef AV_MAKE_PROGRAM
    return tool("ninja/ninja", define(AV_MAKE_PROGRAM), "ninja");
#else
    return tool("ninja/ninja", {}, "ninja");
#endif
}

// pas de nom à chercher : sans compilateur connu, cmake prend celui du système
QString compiler() {
#ifdef AV_CXX_COMPILER
    return tool("mingw/bin/g++", define(AV_CXX_COMPILER), {});
#else
    return tool("mingw/bin/g++", {}, {});
#endif
}

#ifdef Q_OS_WIN
// cl.exe ne marche que dans l'environnement de visual studio (INCLUDE, LIB, rc.exe) : celui de vcvarsall.bat, lu une fois
// cl est dans VC/Tools/MSVC/<version>/bin/Host<hôte>/<cible>, vcvarsall dans VC/Auxiliary/Build
QProcessEnvironment msvcEnvironment(const QString& cl, const QProcessEnvironment& base) {
    static QString cachedFor;
    static QProcessEnvironment cached;
    if (base.contains("VCINSTALLDIR")) return base;   // éditeur lancé depuis une invite développeur
    if (cl == cachedFor) return cached;
    QDir dir = QFileInfo(cl).absoluteDir();
    const QString target = dir.dirName().toLower();
    dir.cdUp();
    const QString host = dir.dirName().mid(4).toLower();
    dir.cdUp();
    dir.cdUp();
    const QString version = dir.dirName();
    const QString vcvars = QDir::cleanPath(dir.absoluteFilePath("../../../Auxiliary/Build/vcvarsall.bat"));
    if (!QFileInfo::exists(vcvars)) {
        LogCapture::instance().post(LogLevel::Warning, "[Build] vcvarsall.bat introuvable : " + vcvars);
        return base;
    }
    const QString arch = host == target ? target : host + "_" + target;
    QProcess p;
    p.setProcessEnvironment(base);
    p.setProgram("cmd.exe");
    p.setNativeArguments(QString("/s /c \"\"%1\" %2 -vcvars_ver=%3 >nul && set\"").arg(QDir::toNativeSeparators(vcvars), arch, version));
    p.start();
    if (!p.waitForFinished(60000) || p.exitCode() != 0) {
        LogCapture::instance().post(LogLevel::Warning, "[Build] vcvarsall.bat a échoué : " + vcvars);
        return base;
    }
    QProcessEnvironment env;
    for (const QString& line : QString::fromLocal8Bit(p.readAllStandardOutput()).split("\r\n", Qt::SkipEmptyParts)) {
        const qsizetype eq = line.indexOf('=');
        if (eq > 0) env.insert(line.left(eq), line.mid(eq + 1));
    }
    cachedFor = cl;
    cached = env;
    return env;
}
#endif

QString generator() {
    if (!makeProgram().isEmpty()) return "Ninja";
#ifdef Q_OS_WIN
    return "MinGW Makefiles";
#else
    return "Unix Makefiles";
#endif
}

// même compilateur et type de build que le moteur : un module doit avoir son abi c++
QJsonObject cacheVariables(const QString& sdk) {
    QJsonObject vars{ { "AngeVault_DIR", sdk }, { "CMAKE_EXPORT_COMPILE_COMMANDS", "ON" } };
#ifdef AV_BUILD_TYPE
    if (!define(AV_BUILD_TYPE).isEmpty()) vars["CMAKE_BUILD_TYPE"] = define(AV_BUILD_TYPE);
#endif
    if (const QString make = makeProgram(); !make.isEmpty()) vars["CMAKE_MAKE_PROGRAM"] = make;
    if (const QString cxx = compiler(); !cxx.isEmpty()) vars["CMAKE_CXX_COMPILER"] = cxx;
    return vars;
}

// CMakeUserPresets.json : l'ide ouvre le dossier avec le même build que l'éditeur (autocomplétion)
// réécrit à chaque compilation s'il est à nous, jamais s'il vient de l'utilisateur
void writePresets(const QString& projectDir, const QJsonObject& vars) {
    QFile file(projectDir + "/CMakeUserPresets.json");
    if (file.exists()) {
        if (!file.open(QIODevice::ReadOnly)) return;
        const QJsonObject old = QJsonDocument::fromJson(file.readAll()).object();
        file.close();
        if (!old.value("vendor").toObject().contains("angevault")) return;
    }
    const QJsonObject configure{ { "name", "angevault" }, { "displayName", "AngeVault" }, { "generator", generator() },
                                 { "binaryDir", "${sourceDir}/.build/cmake" }, { "cacheVariables", vars } };
    const QJsonObject root{ { "version", 3 }, { "vendor", QJsonObject{ { "angevault", QJsonObject() } } },
                            { "configurePresets", QJsonArray{ configure } },
                            { "buildPresets", QJsonArray{ QJsonObject{ { "name", "angevault" }, { "configurePreset", "angevault" } } } } };
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) file.write(QJsonDocument(root).toJson());
}

bool writeIfMissing(const QString& path, const QString& content, QString* error) {
    QFile file(path);
    if (file.exists()) return true;
    if (!file.open(QIODevice::WriteOnly) || file.write(content.toUtf8()) < 0) {
        if (error) *error = "Écriture impossible : " + path;
        return false;
    }
    return true;
}

// nom de cible cmake : lettres, chiffres et _
QString identifier(const QString& name) {
    QString id;
    for (const QChar c : name.toLower()) id += (c.isLetterOrNumber() && c.unicode() < 128) ? c : QChar('_');
    if (id.isEmpty() || id[0].isDigit()) id.prepend("game_");
    return id;
}
} // namespace

ProjectBuild::ProjectBuild(QObject* parent) : QObject(parent) {
    m_process.setProcessChannelMode(QProcess::MergedChannels);
    connect(&m_process, &QProcess::readyReadStandardOutput, this, [this] { readOutput(); });
    connect(&m_process, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        readOutput(true);
        const bool ok = status == QProcess::NormalExit && code == 0;
        if (ok && !m_steps.isEmpty()) { next(); return; }
        // toujours lié contre l'ancien moteur : rien n'a été recompilé (fichiers du moteur mis à jour avec des dates plus vieilles)
        if (ok && !m_clean && !GameModule::upToDate(m_projectDir.toStdString())) {
            m_clean = true;
            LogCapture::instance().post(LogLevel::Info, "[Build] moteur mis à jour : tout est recompilé");
            QDir(m_projectDir + "/.build/cmake").removeRecursively();
            m_steps = m_all;
            next();
            return;
        }
        m_steps.clear();
        emit finished(ok, ok && modified(m_module) != m_before);
    });
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart) return;   // pas de finished dans ce cas
        LogCapture::instance().post(LogLevel::Error, "[Build] lancement impossible : " + m_process.program());
        m_steps.clear();
        emit finished(false, false);
    });
}

ProjectBuild::~ProjectBuild() {
    // éditeur fermé pendant la compilation : plus personne n'écoute
    disconnect(&m_process, nullptr, this, nullptr);
    if (isRunning()) {
        m_process.kill();
        m_process.waitForFinished(2000);
    }
}

bool ProjectBuild::start(const QString& projectDir, QString* error) {
    auto fail = [error](const QString& message) { if (error) *error = message; return false; };
    if (isRunning()) return fail("Compilation en cours");
    m_cmake = cmakeProgram();
    if (m_cmake.isEmpty()) return fail("cmake introuvable");
    const QString sdk = sdkDir();
    if (sdk.isEmpty()) return fail("SDK introuvable");

    const QJsonObject vars = cacheVariables(sdk);
    writePresets(projectDir, vars);
    // configuré à chaque fois : rapide, et suit l'éditeur s'il a été déplacé ou mis à jour
    const QString build = projectDir + "/.build/cmake";
    QStringList configure{ "-S", projectDir, "-B", build, "-G", generator() };
    for (auto it = vars.begin(); it != vars.end(); ++it) configure << "-D" + it.key() + "=" + it.value().toString();
    m_steps = m_all = { configure, { "--build", build } };
    m_projectDir = projectDir;
    m_clean = false;

    // mingw livré : ses outils (as, ld) doivent être dans le PATH du compilateur
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    if (const QString mingw = bundled("mingw/bin"); !mingw.isEmpty()) env.insert("PATH", QDir::toNativeSeparators(mingw) + QDir::listSeparator() + env.value("PATH"));
#ifdef Q_OS_WIN
    if (const QString cxx = compiler(); QFileInfo(cxx).fileName().compare("cl.exe", Qt::CaseInsensitive) == 0) env = msvcEnvironment(cxx, env);
#endif
    m_process.setProcessEnvironment(env);

    m_module = QString::fromStdString(GameModule::path(projectDir.toStdString()));
    m_before = modified(m_module);
    m_pending.clear();
    next();
    return true;
}

void ProjectBuild::next() {
    const QStringList args = m_steps.takeFirst();
    LogCapture::instance().post(LogLevel::Info, "[Build] cmake " + args.mid(0, 2).join(' '));
    m_process.start(m_cmake, args);
}

void ProjectBuild::readOutput(bool flush) {
    m_pending += m_process.readAllStandardOutput();
    if (flush && !m_pending.isEmpty() && !m_pending.endsWith('\n')) m_pending += '\n';
    qsizetype end;
    while ((end = m_pending.indexOf('\n')) >= 0) {
        const QString line = QString::fromLocal8Bit(m_pending.left(end)).trimmed();
        m_pending.remove(0, end + 1);
        if (!line.isEmpty()) LogCapture::instance().post(levelOf(line), line);
    }
}

bool ProjectBuild::createCode(const QString& projectDir, const QString& name, QString* error) {
    const QString id = identifier(name);
    QDir dir(projectDir);
    for (const char* sub : { "components", "behaviors", "systems" }) dir.mkpath(sub);
    const QString cmake = QString(
        "cmake_minimum_required(VERSION 3.28)\n"
        "project(%1 CXX)\n"
        "# sdk du moteur : chemin donné par CMakeUserPresets.json, écrit par l'éditeur (Exécuter > Compiler)\n"
        "find_package(AngeVault REQUIRED)\n"
        "# components/, behaviors/, systems/ compilés en .build/game.so, chargé par l'éditeur et le player\n"
        "av_game_module(%1)\n").arg(id);
    const QString example =
        "#pragma once\n"
        "// exemple : glisser ce fichier sur une entité, Exécuter > Compiler (Ctrl+B) après chaque changement\n"
        "#include \"components/transform2d.h\"\n"
        "#include \"ecs/behavior.h\"\n"
        "#include \"ecs/behavior_factory.h\"\n"
        "#include \"ecs/registry.h\"\n"
        "\n"
        "struct RotateBehavior : IBehavior {\n"
        "    PROPERTY(float, degreesPerSecond, 90.f)\n"
        "\n"
        "    void onUpdate(Entity self, Registry& registry, float dt) override {\n"
        "        if (!registry.hasComponent<Transform2D>(self)) return;\n"
        "        Transform2D& t = registry.getComponent<Transform2D>(self);\n"
        "        t.setRotation(t.getRotation() + sf::degrees(degreesPerSecond * dt));\n"
        "    }\n"
        "};\n"
        "REGISTER_BEHAVIOR(RotateBehavior)\n";
    // ide prêt avant le premier ctrl+b : presets et cmake à utiliser (celui livré sous windows)
    const QString sdk = sdkDir();
    if (!sdk.isEmpty()) writePresets(projectDir, cacheVariables(sdk));
    dir.mkpath(".vscode");
    const QJsonObject vscode{ { "cmake.useCMakePresets", "always" }, { "cmake.cmakePath", cmakeProgram() } };
    return writeIfMissing(dir.filePath("CMakeLists.txt"), cmake, error)
        && writeIfMissing(dir.filePath(".gitignore"), ".build/\nCMakeUserPresets.json\n.vscode/\n", error)
        && writeIfMissing(dir.filePath(".vscode/settings.json"), QString::fromUtf8(QJsonDocument(vscode).toJson()), error)
        && writeIfMissing(dir.filePath("behaviors/rotate_behavior.h"), example, error);
}
