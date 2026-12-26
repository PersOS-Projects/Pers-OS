#include <QApplication>
#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QCryptographicHash>
#include <QDir>
#include <QFileDialog>
#include <QFile>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProcess>
#include <QPushButton>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTextCursor>
#include <QVBoxLayout>
#include <unistd.h>

namespace {
bool validProfile(const QString &name)
{
    static const QRegularExpression pattern("^[A-Za-z0-9][A-Za-z0-9._-]{0,63}$");
    return pattern.match(name).hasMatch();
}

bool validGame(const QString &path)
{
    const QFileInfo file(path);
    return file.isFile() && file.isReadable() &&
           file.suffix().compare("exe", Qt::CaseInsensitive) == 0;
}

QString defaultProfile(const QString &path)
{
    return "game-" + QString::fromLatin1(QCryptographicHash::hash(
        QFileInfo(path).canonicalPath().toUtf8(), QCryptographicHash::Sha256).toHex().left(16));
}

QString prefixPath(const QString &base, bool proton, const QString &name)
{
    return QDir(base).filePath(QString(proton ? "proton/" : "wine/") + name);
}

QProcessEnvironment runnerEnvironment(QProcessEnvironment env, bool proton, const QString &prefix)
{
    for (const auto &key : {"WINEARCH", "WINE", "WINESERVER", "PROTONPATH", "GAMEID",
                           "STEAM_COMPAT_DATA_PATH", "STEAM_COMPAT_INSTALL_PATH", "PROTON_VERB"})
        env.remove(key);
    env.insert("WINEPREFIX", prefix);
    if (proton) {
        env.insert("PROTONPATH", "GE-Proton");
        env.insert("GAMEID", "umu-default");
    }
    return env;
}

QStringList command(bool proton, const QString &exe, const QStringList &arguments,
                    const QString &gameMode, const QString &offload)
{
    QStringList result{proton ? "/usr/bin/umu-run" : "/usr/bin/wine", exe};
    result.append(arguments);
    if (!offload.isEmpty()) {
        result.prepend("launch");
        result.prepend(offload);
    }
    if (!gameMode.isEmpty())
        result.prepend(gameMode);
    return result;
}

class GameWindow : public QWidget {
public:
    GameWindow(const QString &initial, bool proton, bool discrete)
    {
        setWindowTitle("Windows Games");
        resize(620, 480);
        auto *layout = new QVBoxLayout(this);
        auto *title = new QLabel("<h2>Windows Games</h2>Run your Windows games without leaving Pers OS.");
        title->setWordWrap(true);
        layout->addWidget(title);
        auto *form = new QFormLayout;
        layout->addLayout(form);
        auto *fileRow = new QHBoxLayout;
        file = new QLineEdit;
        file->setPlaceholderText("Choose a Windows .exe");
        auto *browse = new QPushButton("Browse…");
        fileRow->addWidget(file, 1);
        fileRow->addWidget(browse);
        form->addRow("Game", fileRow);
        runner = new QComboBox;
        runner->addItems({"Proton (GE-Proton)", "Wine"});
        runner->setCurrentIndex(proton ? 0 : 1);
        form->addRow("Compatibility", runner);
        profile = new QLineEdit;
        profile->setPlaceholderText("Generated automatically");
        form->addRow("Game profile", profile);
        args = new QLineEdit;
        args->setPlaceholderText("Optional launch arguments");
        form->addRow("Arguments", args);
        gameMode = new QCheckBox("Use GameMode");
        gameMode->setEnabled(!QStandardPaths::findExecutable("gamemoderun").isEmpty());
        gameMode->setChecked(gameMode->isEnabled());
        gpu = new QCheckBox("Prefer a discrete GPU (if available)");
        gpu->setEnabled(!QStandardPaths::findExecutable("switcherooctl").isEmpty());
        gpu->setChecked(gpu->isEnabled() && discrete);
        layout->addWidget(gameMode);
        layout->addWidget(gpu);
        auto *hint = new QLabel("Proton downloads its compatibility runtime on first use. "
                                "Only run executables you trust. Steam games can use Steam’s built-in Proton.");
        hint->setWordWrap(true);
        layout->addWidget(hint);
        auto *buttons = new QHBoxLayout;
        play = new QPushButton("Launch game");
        steam = new QPushButton("Open Steam");
        buttons->addWidget(play);
        buttons->addWidget(steam);
        layout->addLayout(buttons);
        status = new QLabel("Ready");
        layout->addWidget(status);
        output = new QPlainTextEdit;
        output->setReadOnly(true);
        output->setMaximumBlockCount(1000);
        output->setPlaceholderText("Game and runtime output");
        layout->addWidget(output, 1);
        process.setProcessChannelMode(QProcess::MergedChannels);
        connect(browse, &QPushButton::clicked, this, [this] {
            const auto path = QFileDialog::getOpenFileName(this, "Choose Windows game", file->text(),
                                                            "Windows executables (*.exe *.EXE)");
            if (!path.isEmpty()) file->setText(path);
        });
        connect(file, &QLineEdit::textChanged, this, [this] {
            profile->setText(validGame(file->text()) ? defaultProfile(file->text()) : QString());
        });
        connect(play, &QPushButton::clicked, this, [this] { launchGame(); });
        connect(steam, &QPushButton::clicked, this, [this] {
            if (geteuid() == 0 || !QProcess::startDetached("/usr/bin/steam", {}))
                QMessageBox::warning(this, "Steam", "Open Steam from a regular user account with Steam installed.");
        });
        connect(&process, &QProcess::readyReadStandardOutput, this, [this] {
            output->moveCursor(QTextCursor::End);
            output->insertPlainText(QString::fromLocal8Bit(process.readAllStandardOutput()));
            output->ensureCursorVisible();
        });
        connect(&process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
            status->setText("Launch error: " + process.errorString());
            if (error == QProcess::FailedToStart) play->setEnabled(true);
        });
        connect(&process, &QProcess::finished, this, [this](int code, QProcess::ExitStatus exit) {
            play->setEnabled(true);
            status->setText(exit == QProcess::NormalExit && code == 0
                ? "Game exited" : QString("Game exited with an error (%1). See output above.").arg(code));
        });
        if (!initial.isEmpty()) file->setText(initial);
    }
protected:
    void closeEvent(QCloseEvent *event) override
    {
        if (process.state() != QProcess::NotRunning) {
            QMessageBox::information(this, "Game running", "Minimize this window while your game is running.");
            event->ignore();
        } else QWidget::closeEvent(event);
    }
private:
    void launchGame()
    {
        if (process.state() != QProcess::NotRunning) return;
        const auto warn = [this](const QString &message) {
            QMessageBox::warning(this, "Cannot launch", message);
        };
        if (geteuid() == 0) return warn("Use a regular user account, not root.");
        if (!validGame(file->text())) return warn("Choose a readable Windows .exe file.");
        if (!validProfile(profile->text()))
            return warn("Use a profile name with 1–64 letters, numbers, dots, hyphens or underscores; start with a letter or number.");
        const bool proton = runner->currentIndex() == 0;
        const QString base = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
                             + "/pers-windows-games/prefixes";
        const QString prefix = prefixPath(base, proton, profile->text());
        if (!QDir().mkpath(prefix)) return warn("Cannot create the game profile.");
        const QString exe = QFileInfo(file->text()).absoluteFilePath();
        auto cmd = command(proton, exe, QProcess::splitCommand(args->text()),
                           gameMode->isChecked() ? QStandardPaths::findExecutable("gamemoderun") : QString(),
                           gpu->isChecked() ? QStandardPaths::findExecutable("switcherooctl") : QString());
        if (!QFileInfo(proton ? "/usr/bin/umu-run" : "/usr/bin/wine").isExecutable())
            return warn("The selected compatibility runner is missing.");
        process.setProcessEnvironment(runnerEnvironment(QProcessEnvironment::systemEnvironment(), proton, prefix));
        process.setWorkingDirectory(QFileInfo(exe).absolutePath());
        process.setProgram(cmd.takeFirst());
        process.setArguments(cmd);
        output->clear();
        play->setEnabled(false);
        status->setText(proton ? "Starting Proton (first launch may download files)…" : "Starting Wine…");
        process.start();
    }
    QLineEdit *file, *profile, *args;
    QComboBox *runner;
    QCheckBox *gameMode, *gpu;
    QPushButton *play, *steam;
    QLabel *status;
    QPlainTextEdit *output;
    QProcess process;
};

int selfTest()
{
    QTemporaryDir tmp;
    if (!tmp.isValid()) return 1;
    const auto exe = tmp.filePath("game with spaces.EXE");
    QFile f(exe);
    if (!f.open(QIODevice::WriteOnly)) return 2;
    f.close();
    if (!validGame(exe) || validGame(tmp.path()) || validGame(tmp.filePath("missing.exe"))) return 3;
    if (!validProfile(defaultProfile(exe)) || validProfile("../evil") || validProfile(".") ||
        validProfile("bad/name") || validProfile(QString(65, 'a'))) return 4;
    const auto wine = prefixPath(tmp.path(), false, "example");
    const auto proton = prefixPath(tmp.path(), true, "example");
    if (wine == proton) return 5;
    QProcessEnvironment inherited;
    inherited.insert("WINEARCH", "win32");
    inherited.insert("PROTONPATH", "other");
    const auto env = runnerEnvironment(inherited, true, proton);
    if (env.value("WINEPREFIX") != proton || env.value("PROTONPATH") != "GE-Proton" ||
        env.contains("WINEARCH") || runnerEnvironment(inherited, false, wine).contains("PROTONPATH")) return 6;
    if (command(true, exe, {"--flag", "two words"}, "/usr/bin/gamemoderun", "/usr/bin/switcherooctl") !=
        QStringList{"/usr/bin/gamemoderun", "/usr/bin/switcherooctl", "launch", "/usr/bin/umu-run",
                    exe, "--flag", "two words"}) return 7;
    if (command(false, exe, {}, {}, {}) != QStringList{"/usr/bin/wine", exe}) return 8;
    GameWindow window(exe, true, false);
    return 0;
}
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    app.setApplicationName("Windows Games");
    app.setDesktopFileName("pers-windows-games");
    const auto arguments = app.arguments().mid(1);
    if (arguments == QStringList{"--self-test"}) return selfTest();
    QString initial;
    bool proton = true, discrete = false;
    for (const auto &arg : arguments) {
        if (arg == "--wine") proton = false;
        else if (arg == "--proton") proton = true;
        else if (arg == "--discrete") discrete = true;
        else if (!arg.startsWith('-') && initial.isEmpty()) initial = arg;
    }
    GameWindow window(initial, proton, discrete);
    window.show();
    return app.exec();
}
