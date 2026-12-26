#include <QApplication>
#include <QAction>
#include <optional>
#include <QCheckBox>
#include <QClipboard>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusReply>
#include <QDBusVariant>
#include <QDir>
#include <QFileDialog>
#include <QLabel>
#include <QMessageBox>
#include <QProcess>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTabWidget>
#include <QThread>
#include <QTimer>
#include <QTextStream>
#include <QTemporaryDir>
#include <QDBusConnectionInterface>
#include <QVBoxLayout>

namespace {
constexpr qint64 GiB = 1024LL * 1024 * 1024;

qint64 availableMemory()
{
    QFile info("/proc/meminfo");
    if (info.open(QIODevice::ReadOnly)) {
        for (const auto &line : info.readAll().split('\n'))
            if (line.startsWith("MemAvailable:"))
                return line.simplified().split(' ').value(1).toLongLong() * 1024;
    }
    return 0;
}

// Leave one thread and 2 GiB for interactive use. Budget 1.5 GiB per compiler.
int buildJobs(int threads, qint64 available)
{
    return int(qBound(qint64(1), (available - 2 * GiB) / (3 * GiB / 2),
                              qint64(qMax(1, threads - 1))));
}

QProcessEnvironment buildEnvironment(QProcessEnvironment env, int jobs, bool cache)
{
    const auto count = QString::number(jobs);
    if (!env.contains("CMAKE_BUILD_PARALLEL_LEVEL"))
        env.insert("CMAKE_BUILD_PARALLEL_LEVEL", count);
    if (!env.contains("CARGO_BUILD_JOBS"))
        env.insert("CARGO_BUILD_JOBS", count);
    if (env.value("MAKEFLAGS").isEmpty() && !env.contains("MAKELEVEL"))
        env.insert("MAKEFLAGS", "-j" + count);
    if (cache) {
        for (auto key : {"CMAKE_C_COMPILER_LAUNCHER", "CMAKE_CXX_COMPILER_LAUNCHER"})
            if (!env.contains(key))
                env.insert(key, "ccache");
    }
    return env;
}

QStringList gameCommand(const QString &game, bool gpu)
{
    QStringList command;
    if (gpu)
        command << "switcherooctl" << "launch";
    return command << "gamemoderun" << game;
}

bool hasSecondGpu()
{
    if (QStandardPaths::findExecutable("switcherooctl").isEmpty())
        return false;
    auto msg = QDBusMessage::createMethodCall("net.hadess.SwitcherooControl",
        "/net/hadess/SwitcherooControl", "org.freedesktop.DBus.Properties", "Get");
    msg << QString("net.hadess.SwitcherooControl") << QString("HasDualGpu");
    QDBusReply<QDBusVariant> reply = QDBusConnection::systemBus().call(msg, QDBus::Block, 1000);
    return reply.isValid() && reply.value().variant().toBool();
}

// Use a dedicated connection so leaving Gaming also cancels a late D-Bus
// reply. The daemon drops holds when the requesting connection closes.
bool requestGamingPower(bool enable)
{
    const QString name = "pers-gaming-power";
    QDBusConnection::disconnectFromBus(name);
    if (!enable)
        return false;
    auto bus = QDBusConnection::connectToBus(QDBusConnection::SystemBus, name);
    const QString service = "org.freedesktop.UPower.PowerProfiles";
    auto msg = QDBusMessage::createMethodCall(service,
        "/org/freedesktop/UPower/PowerProfiles", service, "HoldProfile");
    msg << QString("performance") << QString("Gaming mode") << QString("pers-performance");
    QDBusReply<uint> reply = bus.call(msg, QDBus::Block, 1500);
    if (!reply.isValid())
        QDBusConnection::disconnectFromBus(name);
    return reply.isValid();
}

QString gameModeRequest(bool enable)
{
    auto msg = QDBusMessage::createMethodCall("com.feralinteractive.GameMode",
        "/com/feralinteractive/GameMode", "com.feralinteractive.GameMode",
        enable ? "RegisterGame" : "UnregisterGame");
    msg << int(QCoreApplication::applicationPid());
    QDBusReply<int> reply = QDBusConnection::sessionBus().call(msg, QDBus::Block, 5000);
    if (!reply.isValid())
        return reply.error().message();
    return reply.value() == 0 ? QString() : QString("GameMode declined the request.");
}

QLabel *description(const QString &text)
{
    auto label = new QLabel(text);
    label->setWordWrap(true);
    label->setTextFormat(Qt::PlainText);
    return label;
}

bool launch(QWidget *window, QStringList command, const QString &folder,
            const QProcessEnvironment &env = QProcessEnvironment::systemEnvironment())
{
    QProcess process;
    process.setProgram(command.takeFirst());
    process.setArguments(command);
    process.setWorkingDirectory(folder);
    process.setProcessEnvironment(env);
    if (process.startDetached())
        return true;
    QMessageBox::warning(window, "Launch failed", process.errorString());
    return false;
}

// Fish calls this without a display. Only emit values added by buildEnvironment.
int printBuildDefaults()
{
    QSettings settings("Pers", "Performance");
    if (!settings.value("development", false).toBool())
        return 0;
    const int threads = qMax(1, QThread::idealThreadCount());
    const int jobs = qBound(0, settings.value("jobs", 0).toInt(), threads);
    const auto env = QProcessEnvironment::systemEnvironment();
    auto result = buildEnvironment(env, jobs ? jobs : buildJobs(threads, availableMemory()),
                                   settings.value("cache", true).toBool());
    QTextStream out(stdout);
    for (const auto key : {"CMAKE_BUILD_PARALLEL_LEVEL", "CARGO_BUILD_JOBS", "MAKEFLAGS",
                           "CMAKE_C_COMPILER_LAUNCHER", "CMAKE_CXX_COMPILER_LAUNCHER"})
        if (result.contains(key) && !env.contains(key))
            out << key << '=' << result.value(key) << Qt::endl;
    return 0;
}

bool testProfiles()
{
    const QString file = "/tmp/game & test";
    auto env = QProcessEnvironment::systemEnvironment();
    env.insert("MAKEFLAGS", "--jobserver-auth=3,4 -j");
    env.insert("CMAKE_C_COMPILER_LAUNCHER", "custom");
    env.remove("CARGO_BUILD_JOBS");
    const auto result = buildEnvironment(env, 6, true);
    const auto clean = buildEnvironment({}, 3, false);
    return buildJobs(1, 0) == 1 && buildJobs(16, 5 * GiB) == 2 &&
        buildJobs(4, 32 * GiB) == 3 && buildJobs(16, GiB) == 1 &&
        result.value("MAKEFLAGS") == env.value("MAKEFLAGS") &&
        result.value("CMAKE_C_COMPILER_LAUNCHER") == "custom" &&
        result.value("CARGO_BUILD_JOBS") == "6" &&
        clean.value("MAKEFLAGS") == "-j3" && clean.value("CMAKE_BUILD_PARALLEL_LEVEL") == "3" &&
        !clean.contains("CMAKE_CXX_COMPILER_LAUNCHER") &&
        gameCommand("%command%", true).join(' ') == "switcherooctl launch gamemoderun %command%" &&
        gameCommand(file, true) == QStringList{"switcherooctl", "launch", "gamemoderun", file} &&
        gameCommand(file, false) == QStringList{"gamemoderun", file};
}
}

int main(int argc, char **argv)
{
    if (argc == 2 && QByteArray(argv[1]) == "--build-env") {
        QCoreApplication core(argc, argv);
        return printBuildDefaults();
    }
    QApplication app(argc, argv);
    app.setDesktopFileName("pers-performance");
    const bool testing = app.arguments().contains("--self-test");
    std::optional<QTemporaryDir> testSettings;
    if (testing) {
        testSettings.emplace();
        if (!testSettings->isValid())
            return 1;
        QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, testSettings->path());
    }
    QSettings settings("Pers", "Performance");
    QWidget window;
    // Keep a single owner of the gaming request, including while the panel is hidden.
    auto bus = QDBusConnection::sessionBus();
    const QString service = "org.perslinux.Performance";
    const QString path = "/Performance";
    bool canHold = false;
    if (!testing && bus.isConnected()) {
        if (!bus.registerService(service)) {
            if (bus.interface()->isServiceRegistered(service).value()) {
                auto show = QDBusMessage::createTargetedSignal(service, path, service, "Show");
                bus.send(show);
                return 0;
            }
        } else {
            auto reopen = new QAction(&window);
            QObject::connect(reopen, &QAction::triggered, [&window] {
                window.showNormal();
                window.raise();
                window.activateWindow();
            });
            canHold = bus.connect({}, path, service, "Show", reopen, SLOT(trigger()));
        }
    }
    app.setApplicationDisplayName("Performance");
    window.setWindowTitle(app.applicationDisplayName());
    window.setWindowIcon(QIcon::fromTheme("preferences-system-performance",
                                         QIcon::fromTheme("utilities-system-monitor")));
    window.resize(550, 520);
    window.setStyleSheet(R"CSS(
        QWidget { background: #141b1d; color: #e4eeee; }
        QLabel#resources { color: #76ddce; font-weight: bold; }
        QTabWidget::pane { border: 1px solid #364749; border-radius: 8px; }
        QTabBar::tab { background: #263234; padding: 9px 18px; margin-right: 3px; }
        QTabBar::tab:selected { background: #34494a; color: #83f2df; }
        QPushButton, QSpinBox { background: #263234; border: 1px solid #405456;
                                border-radius: 7px; padding: 8px 10px; }
        QPushButton#primary { background: #40c7b5; color: #082623; font-weight: bold; }
        QPushButton:hover { background: #34494a; }
        QPushButton#primary:hover { background: #77dfd0; }
        QPushButton#primary:disabled { background: #263234; color: #a0b0b1; }
        QPushButton:focus, QSpinBox:focus { border-color: #b1fff3; }
        QCheckBox::indicator:unchecked { border: 1px solid #849f9f; border-radius: 3px; }
        QCheckBox:disabled { color: #a0b0b1; }
    )CSS");
    auto layout = new QVBoxLayout(&window);
    layout->setContentsMargins(22, 20, 22, 20);
    layout->setSpacing(14);
    auto title = new QLabel("Performance");
    auto font = title->font();
    font.setBold(true);
    font.setPointSize(19);
    title->setFont(font);
    layout->addWidget(title);
    auto resources = new QLabel;
    resources->setObjectName("resources");
    layout->addWidget(resources);

    enum Mode { Balanced, Gaming, Development };
    int active = settings.value("development", false).toBool() ? Development : Balanced;
    bool powerRequested = false;
    auto status = new QLabel;
    status->setObjectName("resources");
    layout->addWidget(status);
    auto tabs = new QTabWidget;
    layout->addWidget(tabs, 1);
    auto balanced = new QWidget;
    auto gaming = new QWidget;
    auto dev = new QWidget;
    tabs->addTab(balanced, "Balanced");
    tabs->addTab(gaming, "Gaming");
    tabs->addTab(dev, "Development");
    auto defaults = new QVBoxLayout(balanced);
    defaults->setContentsMargins(16, 16, 16, 16);
    defaults->addWidget(description("Use normal system settings. Balanced releases the "
        "GameMode request and stops adding build defaults to new terminals."));
    defaults->addWidget(description("Running games and existing terminals keep their own settings."));
    defaults->addStretch();
    auto games = new QVBoxLayout(gaming);
    games->setContentsMargins(16, 16, 16, 16);
    games->setSpacing(12);
    games->addWidget(description("Gaming keeps GameMode on after closing Settings until "
        "you change modes or sign out. This may increase heat and battery use."));
    games->addWidget(description("Launch here or use the Steam options below. Set textures to High in the game if VRAM allows."));
    const bool dual = !testing && hasSecondGpu();
    auto gpu = new QCheckBox(dual ? "Prefer the secondary GPU for this game"
                                 : "System GPU • no secondary GPU detected");
    gpu->setEnabled(dual);
    gpu->setChecked(dual && settings.value("secondaryGpu", true).toBool());
    games->addWidget(gpu);
    auto play = new QPushButton("Choose game and launch…");
    play->setObjectName("primary");
    games->addWidget(play);
    auto windowsGames = new QPushButton("Launch Windows game…");
    games->addWidget(windowsGames);
    QObject::connect(windowsGames, &QPushButton::clicked, [&] {
        QStringList args;
        if (gpu->isChecked()) args << "--discrete";
        if (!QProcess::startDetached("/usr/bin/pers-windows-games", args))
            QMessageBox::warning(&window, "Windows Games", "Windows Games is not installed.");
    });
    auto copy = new QPushButton;
    games->addWidget(copy);
    auto steam = description("");
    games->addWidget(steam);
    games->addStretch();
    auto updateSteam = [&] {
        copy->setText("Copy Steam launch options");
        steam->setText(gameCommand("%command%", gpu->isChecked()).join(' '));
    };
    updateSteam();
    QObject::connect(gpu, &QCheckBox::clicked, [&](bool checked) {
        settings.setValue("secondaryGpu", checked);
        updateSteam();
    });
    QObject::connect(copy, &QPushButton::clicked, [&] {
        app.clipboard()->setText(steam->text());
        copy->setText("Copied • Steam → Properties → Launch Options");
    });
    QObject::connect(play, &QPushButton::clicked, [&] {
        auto file = QFileDialog::getOpenFileName(&window, "Choose a Linux executable");
        if (file.isEmpty())
            return;
        QFileInfo info(file);
        if (!info.isFile() || !info.isExecutable()) {
            QMessageBox::warning(&window, "Cannot launch", "Choose an executable Linux file.");
            return;
        }
        launch(&window, gameCommand(file, gpu->isChecked()), info.absolutePath());
    });

    auto builds = new QVBoxLayout(dev);
    builds->setContentsMargins(16, 16, 16, 16);
    builds->setSpacing(12);
    builds->addWidget(description("Apply parallel builds to new interactive Fish terminals for "
        "CMake, Cargo and Make. Existing environment overrides take priority."));
    const int threads = qMax(1, QThread::idealThreadCount());
    auto jobs = new QSpinBox;
    jobs->setRange(0, threads);
    jobs->setPrefix("Build jobs   ");
    jobs->setValue(settings.value("jobs", 0).toInt());
    builds->addWidget(jobs);
    builds->addWidget(description("Automatic reserves one CPU thread and estimates 1.5 GiB "
        "per job after leaving 2 GiB free. At least one job always runs."));
    auto refresh = [&] {
        const auto memory = availableMemory();
        const auto ram = memory ? QString::number(double(memory) / GiB, 'f', 1) + " GiB available"
                                : QString("unavailable");
        resources->setText(QString("CPU   %1 threads       RAM   %2").arg(threads).arg(ram));
        jobs->setSpecialValueText(QString("Automatic • %1 build jobs").arg(buildJobs(threads, memory)));
    };
    refresh();
    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, refresh);
    timer.start(3000);
    QObject::connect(&app, &QApplication::lastWindowClosed, &timer, &QTimer::stop);
    QObject::connect(&app, &QApplication::focusWindowChanged, [&](QWindow *w) {
        if (w && !timer.isActive()) {
            refresh();
            timer.start();
        }
    });
    auto cache = new QCheckBox("Use ccache for new CMake C/C++ builds");
    cache->setChecked(settings.value("cache", true).toBool());
    builds->addWidget(cache);
    auto terminal = new QPushButton("Open project terminal…");
    terminal->setObjectName("primary");
    builds->addWidget(terminal);
    builds->addStretch();
    QObject::connect(terminal, &QPushButton::clicked, [&] {
        auto dir = QFileDialog::getExistingDirectory(&window, "Choose project folder");
        if (dir.isEmpty())
            return;
        const int count = jobs->value() ? jobs->value() : buildJobs(threads, availableMemory());
        auto env = buildEnvironment(QProcessEnvironment::systemEnvironment(), count, cache->isChecked());
        // A reused terminal server would inherit its own environment.
        QStringList cmd{"/usr/local/bin/pers-terminal"};
        auto desktop = qEnvironmentVariable("XDG_CURRENT_DESKTOP").toLower();
        if (desktop.contains("xfce"))
            cmd << "--disable-server";
        else if (!desktop.contains("hyprland"))
            cmd << "--separate";
        launch(&window, cmd, dir, env);
    });

    auto apply = new QPushButton;
    apply->setObjectName("primary");
    layout->addWidget(apply);
    auto updateMode = [&] {
        QString summary = "Active mode   •   " + tabs->tabText(active);
        if (active == Gaming)
            summary += powerRequested ? "   •   Performance profile requested"
                                      : "   •   GameMode only";
        status->setText(summary);
        int next = tabs->currentIndex();
        apply->setText(next == active
            ? (active == Development ? "Save development settings" : "Already active")
            : "Switch to " + tabs->tabText(next));
        apply->setEnabled(next != active || active == Development);
    };
    QObject::connect(tabs, &QTabWidget::currentChanged, updateMode);
    QObject::connect(jobs, &QSpinBox::valueChanged, updateMode);
    QObject::connect(cache, &QCheckBox::toggled, updateMode);
    tabs->setCurrentIndex(active);
    updateMode();
    QObject::connect(apply, &QPushButton::clicked, [&] {
        const int next = tabs->currentIndex();
        if ((active == Gaming) != (next == Gaming)) {
            if (!canHold && !testing) {
                QMessageBox::warning(&window, "Gaming unavailable", "No desktop session bus available.");
                return;
            }
            if (!testing) {
                const auto error = gameModeRequest(next == Gaming);
                if (!error.isEmpty()) {
                    QMessageBox::warning(&window, "GameMode unavailable", error);
                    return;
                }
                powerRequested = requestGamingPower(next == Gaming);
            }
        }
        active = next;
        app.setQuitOnLastWindowClosed(active != Gaming);
        settings.setValue("development", active == Development);
        if (active == Development) {
            settings.setValue("jobs", jobs->value());
            settings.setValue("cache", cache->isChecked());
        }
        settings.sync();
        updateMode();
        if (active == Development)
            apply->setText("Saved • applies to new terminals");
        if (settings.status() != QSettings::NoError)
            QMessageBox::warning(&window, "Settings error", "Could not save your terminal defaults.");
    });
    QObject::connect(&app, &QApplication::aboutToQuit, [&] {
        if (active == Gaming && !testing) {
            requestGamingPower(false);
            gameModeRequest(false);
        }
    });
    window.show();
    if (testing) {
        for (int mode : {Gaming, Development, Gaming, Balanced}) {
            tabs->setCurrentIndex(mode);
            apply->click();
            app.processEvents();
            if (mode == Gaming) {
                window.close();
                app.processEvents();
                if (window.isVisible())
                    return 1;
                window.showNormal();
            }
            if (active != mode || app.quitOnLastWindowClosed() == (mode == Gaming) ||
                settings.value("development").toBool() != (mode == Development))
                return 1;
        }
        return testProfiles() && !gpu->isEnabled() && steam->text() == "gamemoderun %command%" ? 0 : 1;
    }
    return app.exec();
}
