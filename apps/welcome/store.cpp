#include "store-catalog.h"

#include <QApplication>
#include <QCloseEvent>
#include <QComboBox>
#include <QDateTime>
#include <QDialog>
#include <QDir>
#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QLockFile>
#include <QPointer>
#include <memory>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProcess>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QStandardPaths>
#include <QTextCursor>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>
#include <functional>

using namespace StoreCatalog;

namespace {

QLabel *label(const QString &text, const char *role = nullptr, bool wrap = false)
{
    auto *l = new QLabel(text);
    l->setTextFormat(Qt::PlainText);
    l->setWordWrap(wrap);
    if (role) l->setObjectName(role);
    return l;
}

QPushButton *button(const QString &text, const char *role = nullptr)
{
    auto *b = new QPushButton(text);
    if (role) b->setObjectName(role);
    b->setCursor(Qt::PointingHandCursor);
    return b;
}

QProcessEnvironment commandEnvironment()
{
    auto env = QProcessEnvironment::systemEnvironment();
    env.insert("LC_ALL", "C");
    env.insert("LANG", "C");
    env.remove("LANGUAGE");
    return env;
}

struct Result {
    int code;
    QString output, error;
};

using ReadCallback = std::function<void(Result)>;
void readCommand(QObject *owner, const QString &program, const QStringList &args,
                 const QProcessEnvironment &env, ReadCallback done)
{
    auto *process = new QProcess(owner);
    process->setProcessEnvironment(env);
    auto finish = [process, done = std::move(done)](int code) {
        if (process->property("reported").toBool()) return;
        process->setProperty("reported", true);
        QString error = QString::fromUtf8(process->readAllStandardError());
        if (code < 0 && error.isEmpty()) error = process->errorString();
        auto result = Result{code, QString::fromUtf8(process->readAllStandardOutput()), error};
        process->deleteLater();
        done(std::move(result));
    };
    QObject::connect(process, &QProcess::errorOccurred, owner, [finish](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart) finish(-1);
    });
    QObject::connect(process, &QProcess::finished, owner, [finish](int code, QProcess::ExitStatus exit) {
        finish(exit == QProcess::NormalExit ? code : -1);
    });
    // The catalog refresh is read-only with respect to the system database.
    // Timeouts never terminate a real package transaction.
    QTimer::singleShot(180000, process, [process] {
        if (process->state() != QProcess::NotRunning) process->kill();
    });
    process->start(program, args);
}

struct Collection {
    const char *title, *subtitle, *icon, *color;
    QStringList names, keywords;
};

const QList<Collection> collections = {
    {"Productivity", "Work, notes and office", "applications-office", "#2B725E",
        {"libreoffice-fresh", "libreoffice-still", "kate", "okular", "thunderbird", "onlyoffice-desktopeditors", "calibre"},
        {"office suite", "word processor", "note taking", "pdf viewer", "spreadsheet"}},
    {"Development", "Editors and tools", "applications-development", "#445B93",
        {"code", "qtcreator", "git", "rust", "python", "cmake", "neovim", "gcc", "nodejs"},
        {"development environment", "code editor", "compiler", "debugger", "programming language"}},
    {"Creativity", "Art, photos and design", "applications-graphics", "#A06647",
        {"gimp", "krita", "inkscape", "blender", "darktable", "shotcut"},
        {"image editor", "vector graphics", "digital painting", "3d modeling", "photography"}},
    {"Media", "Music and video", "applications-multimedia", "#805F91",
        {"vlc", "mpv", "obs-studio", "audacity", "kdenlive", "rhythmbox", "elisa"},
        {"media player", "audio editor", "video editor", "screen recording", "music player"}},
    {"Games", "Play and explore", "applications-games", "#477C86",
        {"supertuxkart", "supertux", "0ad", "minetest", "luanti", "frozen-bubble", "wesnoth"},
        {"puzzle game", "racing game", "platform game", "strategy game"}},
    {"System", "Utilities and essentials", "applications-system", "#68756B",
        {"gparted", "file-roller", "ark", "htop", "btop", "fastfetch", "baobab", "dolphin", "thunar"},
        {"system monitor", "file manager", "disk usage", "archive manager", "partition editor"}}
};

bool inCollection(const Package &pkg, int index)
{
    if (index < 0 || index >= collections.size()) return true;
    const auto &c = collections[index];
    if (c.names.contains(pkg.name)) return true;
    const auto desc = pkg.description.toLower();
    return std::any_of(c.keywords.cbegin(), c.keywords.cend(), [&](const QString &word) {
        return desc.contains(word);
    });
}

QString displayName(const Package &pkg)
{
    static const QHash<QString, QString> friendly = {
        {"firefox", "Firefox"}, {"gimp", "GIMP"}, {"krita", "Krita"},
        {"inkscape", "Inkscape"}, {"blender", "Blender"}, {"vlc", "VLC"},
        {"libreoffice-fresh", "LibreOffice"}, {"obs-studio", "OBS Studio"},
        {"supertuxkart", "SuperTuxKart"}, {"code", "Code"}, {"kate", "Kate"},
        {"thunderbird", "Thunderbird"}, {"audacity", "Audacity"}, {"gparted", "GParted"},
        {"btop", "btop"}, {"qtcreator", "Qt Creator"}
    };
    return friendly.value(pkg.name, pkg.name);
}

QLabel *packageIcon(const Package &pkg)
{
    static const QHash<QString, QString> aliases = {
        {"libreoffice-fresh", "libreoffice-startcenter"}, {"obs-studio", "com.obsproject.Studio"},
        {"vlc", "vlc"}, {"code", "visual-studio-code"}, {"gparted", "gparted"}
    };
    const auto icon = QIcon::fromTheme(aliases.value(pkg.name, pkg.name));
    auto *tile = label(displayName(pkg).left(2).toUpper(), "packageIcon");
    tile->setFixedSize(52, 52);
    tile->setAlignment(Qt::AlignCenter);
    if (!icon.isNull()) {
        tile->setText({});
        tile->setPixmap(icon.pixmap(36, 36));
    }
    return tile;
}

class TransactionDialog final : public QDialog {
public:
    TransactionDialog(QWidget *parent, const QString &operation, const QString &target)
        : QDialog(parent)
    {
        setWindowTitle("Store");
        resize(720, 475);
        auto *layout = new QVBoxLayout(this);
        state = label("Waiting for administrator authorization…", "section", true);
        layout->addWidget(state);
        progress = new QProgressBar;
        progress->setRange(0, 0);
        progress->setTextVisible(false);
        layout->addWidget(progress);
        log = new QPlainTextEdit;
        log->setReadOnly(true);
        log->setMaximumBlockCount(10000);
        log->setLineWrapMode(QPlainTextEdit::NoWrap);
        log->setAccessibleName("Package transaction details");
        layout->addWidget(log, 1);
        auto *instructions = label("Review the package manager's questions. Reply only when prompted.", "muted", true);
        layout->addWidget(instructions);
        auto *controls = new QHBoxLayout;
        answer = new QLineEdit;
        answer->setPlaceholderText("Response or selection");
        answer->setMaxLength(256);
        yes = button("Yes", "primary");
        no = button("No");
        send = button("Send");
        close = button("Close");
        close->setEnabled(false);
        controls->addWidget(answer, 1);
        controls->addWidget(send);
        controls->addWidget(no);
        controls->addWidget(yes);
        controls->addWidget(close);
        layout->addLayout(controls);
        enableAnswer(false);

        connect(send, &QPushButton::clicked, this, [this] { respond(answer->text()); });
        connect(answer, &QLineEdit::returnPressed, this, [this] { respond(answer->text()); });
        connect(yes, &QPushButton::clicked, this, [this] { respond("y"); });
        connect(no, &QPushButton::clicked, this, [this] { respond("n"); });
        connect(close, &QPushButton::clicked, this, &QDialog::accept);
        process.setProcessChannelMode(QProcess::MergedChannels);
        process.setProcessEnvironment(commandEnvironment());
        connect(&process, &QProcess::readyReadStandardOutput, this, [this] { receive(); });
        connect(&process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
            if (e == QProcess::FailedToStart) finish(-1);
        });
        connect(&process, &QProcess::finished, this, [this](int code, QProcess::ExitStatus result) {
            finish(result == QProcess::NormalExit ? code : -1);
        });
        arguments = {"--disable-internal-agent", "/usr/local/bin/pers-store-transaction", operation};
        if (!target.isEmpty()) arguments << target;
        process.start("/usr/bin/pkexec", arguments);
    }

    void reject() override
    {
        if (finished) QDialog::reject();
    }

protected:
    void closeEvent(QCloseEvent *event) override
    {
        if (!finished) event->ignore();
        else QDialog::closeEvent(event);
    }

private:
    QProcess process;
    QPlainTextEdit *log;
    QLabel *state;
    QProgressBar *progress;
    QLineEdit *answer;
    QPushButton *yes, *no, *send, *close;
    QString tail;
    QStringList arguments;
    bool fallbackStarted = false;
    bool finished = false, waiting = false;

    void enableAnswer(bool enable)
    {
        waiting = enable;
        answer->setEnabled(enable);
        send->setEnabled(enable);
        const bool binary = tail.trimmed().endsWith("[Y/n]") || tail.trimmed().endsWith("[y/N]");
        yes->setEnabled(enable && binary);
        no->setEnabled(enable && binary);
        yes->setDefault(false);
        no->setDefault(false);
        if (enable) answer->setFocus();
    }

    void receive()
    {
        const auto text = QString::fromUtf8(process.readAllStandardOutput());
        if (text.isEmpty()) return;
        log->moveCursor(QTextCursor::End);
        log->insertPlainText(text);
        log->moveCursor(QTextCursor::End);
        tail = (tail + text).right(2048);
        const bool prompt = awaitingAnswer(tail);
        enableAnswer(prompt);
        if (prompt) state->setText("Package manager needs your response");
        else if (text.contains("downloading", Qt::CaseInsensitive))
            state->setText("Downloading packages…");
        else if (text.contains("installing", Qt::CaseInsensitive) || text.contains("upgrading", Qt::CaseInsensitive))
            state->setText("Applying package changes…");
        else state->setText("Processing packages…");
    }

    void respond(const QString &response)
    {
        if (!waiting || process.state() != QProcess::Running) return;
        // Only a single line can be submitted to pacman's prompt.
        if (response.contains('\n') || response.contains('\r')) return;
        tail.clear();
        enableAnswer(false);
        process.write(response.toUtf8() + '\n');
        answer->clear();
        state->setText("Processing packages…");
    }

    void finish(int code)
    {
        if (finished) return;
        receive();
        // Native agents handle authorization on Plasma, GNOME and COSMIC.
        // On minimal sessions, pkexec may explicitly report that no agent
        // exists. Start the installed unprivileged graphical agent once,
        // and retry only this pre-execution authentication failure.
        if (code == 127 && !fallbackStarted &&
            log->toPlainText().trimmed() ==
                "Error executing command as another user: No authentication agent found.") {
            fallbackStarted = true;
            if (QProcess::startDetached("/usr/lib/polkit-kde-authentication-agent-1", {})) {
                state->setText("Starting the graphical authentication agent…");
                tail.clear();
                enableAnswer(false);
                QTimer::singleShot(1800, this, [this] {
                    state->setText("Waiting for administrator authorization…");
                    process.start("/usr/bin/pkexec", arguments);
                });
                return;
            }
        }
        finished = true;
        enableAnswer(false);
        progress->setRange(0, 100);
        progress->setValue(code == 0 ? 100 : 0);
        close->setEnabled(true);
        close->setDefault(true);
        if (code == 0) state->setText("Transaction finished. Store will reload the package list.");
        else if (code == 126) state->setText("Authorization cancelled.");
        else if (code == 127) state->setText("Authorization failed. Check your desktop authentication agent.");
        else state->setText("Transaction failed. Review the package manager output.");
        if (code < 0) log->appendPlainText(process.errorString());
    }
};

class StoreWindow final : public QWidget {
public:
    explicit StoreWindow(bool sampleMode = false) : sample(sampleMode)
    {
        setWindowTitle("Store");
        setWindowIcon(QIcon::fromTheme("system-software-install"));
        setMinimumSize(680, 540);
        resize(920, 740);

        const bool dark = palette().color(QPalette::Window).lightness() < 115;
        const QString base = dark ? "#141C19" : "#F4F7F5";
        const QString panel = dark ? "#1D2A25" : "#FFFFFF";
        const QString ink = dark ? "#E9F3EC" : "#182923";
        const QString muted = dark ? "#A3B8AC" : "#62776C";
        const QString border = dark ? "#34483D" : "#DEE8E1";
        const QString accent = dark ? "#77D6A3" : "#156C49";
        const QString mild = dark ? "#263F34" : "#E0F1E7";
        const QString onAccent = dark ? "#10291C" : "#FFFFFF";
        setStyleSheet(QString(R"CSS(
            QWidget#store, QWidget#storeBody { background: %1; color: %3; }
            QWidget { color: %3; font-size: 13px; }
            QFrame#card, QFrame#navigation { background: %2; border: 1px solid %5; border-radius: 12px; }
            QLabel { background: transparent; }
            QLabel#title { font-size: 30px; font-weight: 750; }
            QLabel#section { font-size: 20px; font-weight: 700; }
            QLabel#rowTitle { font-size: 15px; font-weight: 650; }
            QLabel#muted { color: %4; font-size: 12px; }
            QLabel#packageIcon { background: %7; color: %6; border-radius: 12px; font-size: 19px; font-weight: 700; }
            QLineEdit, QComboBox, QPlainTextEdit { background: %2; border: 1px solid %5; border-radius: 9px; padding: 9px; }
            QLineEdit:focus, QComboBox:focus { border: 1px solid %6; }
            QPushButton { background: %2; border: 1px solid %5; border-radius: 8px; padding: 8px 13px; font-weight: 550; }
            QPushButton:hover { background: %7; }
            QPushButton:focus { border: 1px solid %6; }
            QPushButton#primary { background: %6; color: %8; border: 1px solid %6; }
            QPushButton#primary:hover { background: %6; border: 2px solid %5; padding: 7px 12px; }
            QPushButton#nav { background: transparent; border: 0; padding: 11px 12px; }
            QPushButton#nav:checked { background: %7; color: %6; }
            QPushButton:disabled { background: %1; color: %4; border-color: %5; }
            QScrollArea { border: 0; background: transparent; }
            QProgressBar { border: 0; background: %7; border-radius: 3px; height: 6px; }
            QProgressBar::chunk { background: %6; border-radius: 3px; }
        )CSS").arg(base, panel, ink, muted, border, accent, mild, onAccent));
        setObjectName("store");
        auto *root = new QVBoxLayout(this);
        root->setContentsMargins(26, 22, 26, 18);
        root->setSpacing(13);
        auto *header = new QHBoxLayout;
        header->addWidget(label("Store", "title"), 1);
        refresh = button("Refresh catalog");
        refresh->setIcon(QIcon::fromTheme("view-refresh"));
        header->addWidget(refresh);
        root->addLayout(header);

        searchField = new QLineEdit;
        searchField->setPlaceholderText("Search Arch packages, apps and tools");
        searchField->setClearButtonEnabled(true);
        searchField->setAccessibleName("Search packages");
        searchField->addAction(QIcon::fromTheme("edit-find"), QLineEdit::LeadingPosition);
        root->addWidget(searchField);
        status = label("Reading local packages…", "muted", true);
        root->addWidget(status);
        if (!sample && QFileInfo::exists("/run/archiso/bootmnt"))
            root->addWidget(label("Live session · Package changes may be lost after reboot.", "muted", true));

        scroll = new QScrollArea;
        scroll->setWidgetResizable(true);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        root->addWidget(scroll, 1);

        auto *navFrame = new QFrame;
        navFrame->setObjectName("navigation");
        auto *nav = new QHBoxLayout(navFrame);
        nav->setContentsMargins(6, 6, 6, 6);
        const QStringList names{"Discover", "Search", "Installed", "Updates"};
        const QStringList icons{"applications-other", "edit-find", "system-software-install", "system-software-update"};
        for (int i = 0; i < names.size(); ++i) {
            auto *b = button(names[i], "nav");
            b->setCheckable(true);
            b->setIcon(QIcon::fromTheme(icons[i]));
            navigation << b;
            nav->addWidget(b, 1);
            connect(b, &QPushButton::clicked, this, [this, i] { selectPage(i); });
        }
        root->addWidget(navFrame);

        debounce.setSingleShot(true);
        debounce.setInterval(140);
        connect(&debounce, &QTimer::timeout, this, [this] {
            if (page == 0) page = 1;
            category = -1;
            limit = batchSize;
            render();
        });
        connect(searchField, &QLineEdit::textEdited, this, [this] { debounce.start(); });
        connect(refresh, &QPushButton::clicked, this, [this] { refreshMirrors(); });
        const auto cache = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
        if (!cache.isEmpty()) database = cache + "/mirror-catalog";
        selectPage(0);
        if (!sample) QTimer::singleShot(0, this, [this] {
            loadSnapshot("Reading local packages…", [this] { refreshMirrors(); });
        });
    }

    bool test()
    {
        const QString fixture =
            "extra/firefox 145-1 [installed]\n    Web browser\n"
            "extra/gimp 3.2-1\n    GNU image editor\n"
            "extra/krita 5.2-1\n    Digital painting\n"
            "extra/libreoffice-fresh 25.8-1\n    Office suite\n"
            "extra/blender 5.0-1\n    3D modeling\n"
            "extra/vlc 3.0-1\n    Media player\n"
            "extra/supertuxkart 1.4-1\n    Racing game\n"
            "extra/qtcreator 18-1\n    Development environment\n"
            "extra/btop 1.4-1\n    System monitor\n"
            "testing/firefox 146-1\n    Duplicate\n";
        remote = parseCatalog(fixture);
        installed = parseInstalled("firefox 144-1\nlocal-package 1-1\n");
        updates = parseUpdates("firefox 144-1 -> 145-1\nignored 1 -> 2 [ignored]\n");
        updatesKnown = true;
        rebuildPackages();
        status->setText("Test catalog");
        if (remote.size() != 9 || packages.size() != 10 ||
            search(packages, "firefox").first().installed != "144-1" ||
            search(packages, "image editor").size() != 1 ||
            !search(packages, "[.*").isEmpty() ||
            updates.size() != 1 || !validName("libc++") || validName("--bad") ||
            !awaitingAnswer(":: Proceed with installation? [Y/n] ") ||
            !awaitingAnswer("Enter a number (default=1): ") ||
            awaitingAnswer("Proceed? [Y/n]\nDownloading...")) return false;
        // Exercise all pages and actual widget rendering without a network or root.
        for (int i = 0; i < 4; ++i) {
            selectPage(i);
            QApplication::processEvents();
            if (grab().isNull()) return false;
        }
        selectPage(0);
        return true;
    }

private:
    static constexpr int batchSize = 48;
    bool sample, busy = false, updatesKnown = false;
    QString database;
    std::unique_ptr<QLockFile> mirrorLock;
    QString mirrorStatus;
    QList<Package> remote, packages;
    QHash<QString, QString> installed, updates;
    QLineEdit *searchField;
    QPushButton *refresh;
    QLabel *status;
    QScrollArea *scroll;
    QList<QPushButton *> navigation;
    QTimer debounce;
    int page = 0, category = -1, limit = batchSize;

    QStringList dbArgs() const
    {
        if (!database.isEmpty() && !QDir(database + "/sync").entryList({"*.db"}, QDir::Files).isEmpty())
            return {"--dbpath", database};
        return {};
    }

    void setBusy(bool value, const QString &message)
    {
        busy = value;
        status->setText(message);
        refresh->setEnabled(!busy && !sample);
    }

    void rebuildPackages()
    {
        packages = merge(remote, installed, updates);
    }

    void loadCatalog(QStringList databaseArgs, std::function<void()> completed)
    {
        const auto args = databaseArgs + QStringList{"-Ss", ".", "--color", "never"};
        readCommand(this, "/usr/bin/pacman", args, commandEnvironment(),
                    [this, databaseArgs, completed](Result catalog) {
            if (catalog.code != 0 && !databaseArgs.isEmpty()) {
                // A failed isolated refresh must not make the local catalog inaccessible.
                mirrorStatus = "Mirror catalog unavailable — using system database";
                loadCatalog({}, completed);
                return;
            }
            if (catalog.code == 0) remote = parseCatalog(catalog.output);
            else if (mirrorStatus.isEmpty()) mirrorStatus = "Repository database unavailable";
            auto args = databaseArgs + QStringList{"-Qu", "--color", "never"};
            readCommand(this, "/usr/bin/pacman", args, commandEnvironment(),
                        [this, completed](Result upgrade) {
                // pacman exits 1 with no output when there are no available upgrades.
                updatesKnown = upgrade.code == 0 ||
                               (upgrade.code == 1 && upgrade.error.trimmed().isEmpty());
                updates = parseUpdates(upgrade.output);
                rebuildPackages();
                const auto summary = QString("%1 repository packages · %2 installed")
                                     .arg(remote.size()).arg(installed.size());
                setBusy(false, mirrorStatus.isEmpty() ? summary : mirrorStatus + " · " + summary);
                render();
                if (completed) completed();
            });
        });
    }

    void loadSnapshot(const QString &message, std::function<void()> completed = {})
    {
        setBusy(true, message);
        readCommand(this, "/usr/bin/pacman", {"-Q", "--color", "never"}, commandEnvironment(),
                    [this, completed = std::move(completed)](Result local) {
            if (local.code == 0) installed = parseInstalled(local.output);
            else if (mirrorStatus.isEmpty()) mirrorStatus = "Installed package database unavailable";
            loadCatalog(dbArgs(), completed);
        });
    }

    void refreshMirrors()
    {
        if (busy || sample) return;
        if (database.isEmpty() || !QDir().mkpath(database)) {
            setBusy(false, "Cannot create the Store catalog cache.");
            return;
        }
        mirrorLock = std::make_unique<QLockFile>(database + "/store-refresh.lock");
        mirrorLock->setStaleLockTime(0);
        if (!mirrorLock->tryLock()) {
            mirrorLock.reset();
            setBusy(false, "Another Store window is refreshing the catalog. Try again shortly.");
            return;
        }
        setBusy(true, "Checking configured Arch mirrors…");
        auto env = commandEnvironment();
        env.insert("CHECKUPDATES_DB", database);
        readCommand(this, "/usr/bin/checkupdates", {"--nocolor"}, env, [this](Result result) {
            if (result.code == 0 || result.code == 2) {
                mirrorStatus = "Mirrors checked " + QDateTime::currentDateTime().toString("HH:mm");
            } else {
                mirrorStatus = "Mirror refresh failed — using available local data";
            }
            mirrorLock.reset();
            loadSnapshot("Reading available packages…");
        });
    }

    void selectPage(int index)
    {
        debounce.stop();
        page = index;
        category = -1;
        limit = batchSize;
        if (index != 1) searchField->clear();
        searchField->setPlaceholderText(index == 2 ? "Search installed packages" :
            index == 3 ? "Search available updates" : "Search Arch packages, apps and tools");
        render();
        if (page == 1) searchField->setFocus();
    }

    void clearContent()
    {
        if (auto *old = scroll->takeWidget()) old->deleteLater();
    }

    QVBoxLayout *content()
    {
        clearContent();
        auto *body = new QWidget;
        body->setObjectName("storeBody");
        auto *layout = new QVBoxLayout(body);
        layout->setSizeConstraint(QLayout::SetMinimumSize);
        layout->setContentsMargins(1, 2, 1, 4);
        layout->setSpacing(10);
        scroll->setWidget(body);
        return layout;
    }

    void transact(const QString &op, const Package &pkg = {})
    {
        if (sample) return;
        if (busy) {
            QMessageBox::information(this, "Store", "Wait for the catalog refresh to finish.");
            return;
        }
        QString target;
        QString message;
        if (op == "install") {
            if (pkg.repo.isEmpty()) return;
            target = pkg.target();
            message = "Install " + pkg.name + " and synchronize the system with the configured repositories? "
                      "You can review the transaction before confirming.";
        } else if (op == "download") {
            if (pkg.repo.isEmpty()) return;
            target = pkg.target();
            message = "Download " + pkg.name + " to the system package cache without installing it? "
                      "The current system package database will be used.";
        } else if (op == "remove") {
            target = pkg.name;
            message = "Remove " + pkg.name + "? The package manager will check dependencies and ask for confirmation.";
        } else if (op == "update") {
            message = "Refresh the system repositories and install available updates? "
                      "Review the package manager's transaction before confirming.";
        } else return;
        if (QMessageBox::question(this, "Store", message, QMessageBox::Yes | QMessageBox::No,
                                  QMessageBox::No) != QMessageBox::Yes) return;
        TransactionDialog dialog(this, op, target);
        dialog.exec();
        mirrorStatus.clear();
        loadSnapshot("Reloading installed packages…", [this] { refreshMirrors(); });
    }

    void details(const Package &pkg)
    {
        QDialog dialog(this);
        dialog.setWindowTitle("Store");
        dialog.resize(640, 480);
        auto *layout = new QVBoxLayout(&dialog);
        auto *heading = new QHBoxLayout;
        heading->addWidget(packageIcon(pkg));
        auto *text = new QVBoxLayout;
        text->addWidget(label(displayName(pkg), "section"));
        text->addWidget(label(pkg.name + (pkg.repo.isEmpty() ? " · Local package" : " · " + pkg.repo), "muted"));
        heading->addLayout(text, 1);
        layout->addLayout(heading);
        layout->addWidget(label(pkg.description, nullptr, true));
        auto *metadata = new QPlainTextEdit;
        metadata->setReadOnly(true);
        metadata->setPlainText("Loading package information…");
        layout->addWidget(metadata, 1);
        auto *controls = new QHBoxLayout;
        QString chosen;
        auto add = [&](const QString &title, const QString &action, const char *role = nullptr) {
            auto *b = button(title, role);
            controls->addWidget(b);
            b->setEnabled(!busy && !sample);
            connect(b, &QPushButton::clicked, &dialog, [&, action] { chosen = action; dialog.accept(); });
        };
        if (!pkg.repo.isEmpty()) add("Download only", "download");
        if (!pkg.installed.isEmpty()) add("Remove", "remove");
        controls->addStretch();
        if (!pkg.update.isEmpty()) add("Update system", "update", "primary");
        else if (pkg.installed.isEmpty() && !pkg.repo.isEmpty()) add("Install", "install", "primary");
        auto *close = button("Close");
        controls->addWidget(close);
        connect(close, &QPushButton::clicked, &dialog, &QDialog::reject);
        layout->addLayout(controls);
        if (sample) metadata->setPlainText(pkg.description);
        else {
            auto args = pkg.repo.isEmpty() ? QStringList{"-Qi", "--color", "never", "--", pkg.name}
                                           : dbArgs() + QStringList{"-Si", "--color", "never", "--", pkg.target()};
            readCommand(&dialog, "/usr/bin/pacman", args, commandEnvironment(), [metadata = QPointer<QPlainTextEdit>(metadata)](Result result) {
                if (!metadata) return;
                metadata->setPlainText(result.code == 0 ? result.output : "Package information unavailable.\n" + result.error);
            });
        }
        dialog.exec();
        if (!chosen.isEmpty()) transact(chosen, pkg);
    }

    QWidget *card(const Package &pkg)
    {
        auto *frame = new QFrame;
        frame->setObjectName("card");
        frame->setMinimumHeight(83);
        auto *row = new QHBoxLayout(frame);
        row->setContentsMargins(12, 10, 12, 10);
        row->setSpacing(12);
        row->addWidget(packageIcon(pkg), 0, Qt::AlignVCenter);
        auto *text = new QVBoxLayout;
        text->setSpacing(3);
        const auto title = displayName(pkg);
        auto *name = label(title.size() > 58 ? title.left(55) + "…" : title, "rowTitle", true);
        name->setToolTip(pkg.name);
        text->addWidget(name);
        QString description = pkg.description;
        if (description.size() > 135) description = description.left(132) + "…";
        auto *desc = label(description.isEmpty() ? pkg.name : description, "muted", true);
        desc->setToolTip(pkg.description);
        text->addWidget(desc);
        QString meta = pkg.repo.isEmpty() ? "Local package" : pkg.repo + " · " + pkg.version;
        if (!pkg.installed.isEmpty()) meta += " · Installed " + pkg.installed;
        if (!pkg.update.isEmpty()) meta += " → " + pkg.update;
        text->addWidget(label(meta, "muted", true));
        row->addLayout(text, 1);
        auto *more = button("Details");
        connect(more, &QPushButton::clicked, this, [this, pkg] { details(pkg); });
        row->addWidget(more);
        if (pkg.installed.isEmpty() && !pkg.repo.isEmpty()) {
            auto *install = button("Install", "primary");
            install->setEnabled(!sample);
            connect(install, &QPushButton::clicked, this, [this, pkg] { transact("install", pkg); });
            row->addWidget(install);
        } else if (page == 2 && !pkg.installed.isEmpty()) {
            auto *remove = button("Remove");
            remove->setEnabled(!sample);
            connect(remove, &QPushButton::clicked, this, [this, pkg] { transact("remove", pkg); });
            row->addWidget(remove);
        }
        return frame;
    }

    void list(QVBoxLayout *layout, const QList<Package> &items)
    {
        if (items.isEmpty()) {
            layout->addWidget(label(remote.isEmpty() && page != 2 ?
                "No repository catalog yet. Refresh the catalog to load packages from your mirrors." :
                page == 3 ? (updatesKnown ? "No matching updates in the available catalog." :
                    "Update information unavailable. Refresh the catalog.") : "No matching packages.",
                "muted", true));
            return;
        }
        const int shown = qMin(limit, int(items.size()));
        for (int i = 0; i < shown; ++i) layout->addWidget(card(items[i]));
        if (shown < items.size()) {
            auto *more = button(QString("Show more (%1 of %2)").arg(shown).arg(items.size()));
            layout->addWidget(more);
            connect(more, &QPushButton::clicked, this, [this] {
                limit += batchSize;
                const auto position = scroll->verticalScrollBar()->value();
                render();
                QTimer::singleShot(0, this, [this, position] { scroll->verticalScrollBar()->setValue(position); });
            });
        }
    }

    void discover(QVBoxLayout *layout)
    {
        layout->addWidget(label("Discover", "section"));
        layout->addWidget(label("Software from your configured Arch repositories.", "muted"));
        auto *grid = new QGridLayout;
        grid->setSpacing(9);
        for (int i = 0; i < collections.size(); ++i) {
            const auto &collection = collections[i];
            auto *tile = button(QString("%1\n%2").arg(collection.title, collection.subtitle));
            tile->setMinimumHeight(78);
            tile->setIcon(QIcon::fromTheme(collection.icon));
            tile->setIconSize(QSize(26, 26));
            tile->setStyleSheet(QString("QPushButton { background:%1; color:white; border:0; border-radius:11px; text-align:left; padding:13px; } "
                                       "QPushButton:hover { border:2px solid white; padding:11px; }").arg(collection.color));
            connect(tile, &QPushButton::clicked, this, [this, i] {
                searchField->clear();
                page = 1;
                searchField->setPlaceholderText("Search Arch packages, apps and tools");
                category = i;
                limit = batchSize;
                render();
            });
            grid->addWidget(tile, i / 3, i % 3);
            grid->setColumnStretch(i % 3, 1);
        }
        layout->addLayout(grid);
        layout->addWidget(label("Suggested software", "section"));
        const QStringList suggestions{"firefox", "libreoffice-fresh", "gimp", "vlc", "krita", "qtcreator", "supertuxkart"};
        int added = 0;
        for (const auto &name : suggestions) {
            const auto found = std::find_if(packages.cbegin(), packages.cend(), [&](const Package &pkg) {
                return pkg.name == name && !pkg.repo.isEmpty();
            });
            if (found != packages.cend()) {
                layout->addWidget(card(*found));
                if (++added == 5) break;
            }
        }
        if (!added) layout->addWidget(label("Refresh the catalog to discover software.", "muted"));
    }

    void render()
    {
        for (int i = 0; i < navigation.size(); ++i) navigation[i]->setChecked(page == i);
        auto *layout = content();
        if (page == 0) discover(layout);
        else {
            QList<Package> items;
            if (page == 1) {
                items = search(packages, searchField->text());
                // Results from repositories, with installed local packages on the Installed page.
                items.removeIf([this](const Package &pkg) { return pkg.repo.isEmpty() || !inCollection(pkg, category); });
                auto *heading = new QHBoxLayout;
                heading->addWidget(label(category < 0 ? "Search" : collections[category].title, "section"), 1);
                if (category >= 0) {
                    auto *all = button("All packages");
                    connect(all, &QPushButton::clicked, this, [this] { category = -1; limit = batchSize; render(); });
                    heading->addWidget(all);
                }
                heading->addWidget(label(QString("%1 results").arg(items.size()), "muted"));
                layout->addLayout(heading);
            } else {
                auto *heading = new QHBoxLayout;
                heading->addWidget(label(page == 2 ? "Installed packages" : "Updates", "section"), 1);
                for (const auto &pkg : packages) {
                    if ((page == 2 ? !pkg.installed.isEmpty() : !pkg.update.isEmpty()) &&
                        searchScore(pkg, searchField->text())) items.append(pkg);
                }
                heading->addWidget(label(QString::number(items.size()), "muted"));
                if (page == 3) {
                    auto *update = button("Update system", "primary");
                    update->setEnabled(!sample);
                    connect(update, &QPushButton::clicked, this, [this] { transact("update"); });
                    heading->addWidget(update);
                }
                layout->addLayout(heading);
                if (page == 3) layout->addWidget(label("Arch updates are applied together to keep package dependencies compatible.", "muted", true));
            }
            list(layout, items);
        }
        layout->addStretch();
        layout->activate();
    }
};

} // namespace

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    app.setOrganizationName("PersOS");
    app.setApplicationName("Store");
    app.setApplicationDisplayName("Store");
    app.setDesktopFileName("pers-store");
    if (QIcon::themeName().isEmpty()) QIcon::setThemeName("breeze");
    QIcon::setFallbackThemeName("breeze");
    if (QCoreApplication::arguments().contains("--self-test")) {
        StoreWindow window(true);
        window.show();
        return window.test() ? 0 : 1;
    }
    StoreWindow window;
    window.show();
    return app.exec();
}
