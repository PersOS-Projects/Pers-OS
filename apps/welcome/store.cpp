#include "store-catalog.h"

#include <QApplication>
#include <QCloseEvent>
#include "store-art.h"
#include <QToolButton>
#include <QShortcut>
#include <QDateTime>
#include <QDialog>
#include <QDir>
#include <QFileInfo>
#include <QFile>
#include <QFrame>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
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
#include <QSet>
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
    const char *title, *subtitle;
    StoreArt::Art art;
    const char *start, *end;
    QStringList names, keywords;
};

const QList<Collection> collections = {
    {"Productivity", "Work, notes and office", StoreArt::Art::Papers, "#1263d0", "#63c6ff",
        {"libreoffice-fresh", "libreoffice-still", "kate", "okular", "thunderbird", "onlyoffice-desktopeditors", "calibre"},
        {"office suite", "word processor", "note taking", "pdf viewer", "spreadsheet"}},
    {"Development", "Editors and tools", StoreArt::Art::Terminal, "#5241c7", "#ac85ff",
        {"code", "qtcreator", "git", "rust", "python", "cmake", "neovim", "gcc", "nodejs"},
        {"development environment", "code editor", "compiler", "debugger", "programming language"}},
    {"Creativity", "Art, photos and design", StoreArt::Art::Swatches, "#c32e68", "#ff9593",
        {"gimp", "krita", "inkscape", "blender", "darktable", "shotcut"},
        {"image editor", "vector graphics", "digital painting", "3d modeling", "photography"}},
    {"Media", "Music and video", StoreArt::Art::Music, "#b7284e", "#ff795f",
        {"vlc", "mpv", "obs-studio", "audacity", "kdenlive", "rhythmbox", "elisa"},
        {"media player", "audio editor", "video editor", "screen recording", "music player"}},
    {"Games", "Play and explore", StoreArt::Art::Gamepad, "#a84b11", "#ffb84d",
        {"supertuxkart", "supertux", "0ad", "minetest", "luanti", "frozen-bubble", "wesnoth"},
        {"puzzle game", "racing game", "platform game", "strategy game"}},
    {"System", "Utilities and essentials", StoreArt::Art::Mixer, "#007266", "#34cdbd",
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

// A long package identifier or description must never widen the scroll area.
class ElidedLabel final : public QLabel {
public:
    ElidedLabel(const QString &value, const char *role) : QLabel(value)
    {
        setTextFormat(Qt::PlainText);
        setObjectName(role);
        setToolTip(value);
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setPen(palette().color(QPalette::WindowText));
        p.drawText(contentsRect(), Qt::AlignVCenter | Qt::AlignLeft,
                   fontMetrics().elidedText(text(), Qt::ElideRight, contentsRect().width()));
    }
};

QLabel *packageIcon(const Package &pkg)
{
    static const QHash<QString, QString> aliases = {
        {"libreoffice-fresh", "libreoffice-startcenter"}, {"obs-studio", "com.obsproject.Studio"},
        {"code", "visual-studio-code"}
    };
    const auto icon = QIcon::fromTheme(aliases.value(pkg.name, pkg.name));
    auto *tile = label(displayName(pkg).left(2).toUpper(), "packageIcon");
    tile->setFixedSize(54, 54);
    tile->setAlignment(Qt::AlignCenter);
    const auto pixmap = icon.pixmap(QSize(46, 46), tile->devicePixelRatioF());
    if (!pixmap.isNull()) {
        tile->setPixmap(pixmap);
    } else if (auto art = StoreArt::appIcon(pkg.name, tile->devicePixelRatioF()); !art.isNull()) {
        tile->setPixmap(art);
    } else {
        // Stable colors for packages with no installed application icon.
        const int hue = int(qHash(pkg.name, 0) % 360);
        tile->setStyleSheet(QString("QLabel { color:white; background:qlineargradient("
            "x1:0,y1:0,x2:0.6,y2:1,stop:0 %1,stop:1 %2); }")
            .arg(QColor::fromHsv(hue, 157, 241).name(), QColor::fromHsv((hue + 24) % 360, 212, 178).name()));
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
        auto *instructions = label(operation.startsWith("mirrors-")
            ? "Administrator approval is required to change system mirrors."
            : "Review the package manager's questions. Reply only when prompted.", "muted", true);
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

    bool succeeded() const { return success; }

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
    bool finished = false, waiting = false, success = false;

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
        success = code == 0;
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

class MirrorSettingsDialog final : public QDialog {
public:
    explicit MirrorSettingsDialog(QWidget *parent, bool sample = false) : QDialog(parent)
    {
        setWindowTitle("Store Settings");
        setObjectName("mirrorSettings");
        resize(620, 480);
        auto *layout = new QVBoxLayout(this);
        layout->addWidget(label("Mirrors", "section"));
        layout->addWidget(label("Mirrors are tried from top to bottom. Remove # to enable a "
            "server, or add an HTTP(S) Server line. Prefer HTTPS.", "muted", true));
        editor = new QPlainTextEdit;
        editor->setObjectName("mirrorEditor");
        editor->setAccessibleName("Arch package mirror list");
        editor->setLineWrapMode(QPlainTextEdit::NoWrap);
        editor->setPlaceholderText("Server = https://geo.mirror.pkgbuild.com/$repo/os/$arch");
        layout->addWidget(editor, 1);
        auto *geo = button("Prefer Arch geo mirror");
        geo->setObjectName("mirrorGeo");
        layout->addWidget(geo);
        auto *note = label("Changes affect system package downloads. A copy of the previous "
            "list is saved automatically.", "muted", true);
        layout->addWidget(note);
        auto *row = new QHBoxLayout;
        auto *drivers = button("NVIDIA drivers");
        drivers->setObjectName("nvidiaSettings");
        layout->addWidget(drivers);
        connect(drivers, &QPushButton::clicked, this, [this] {
            operation = "nvidia";
            accept();
        });
        auto *restore = button("Restore previous");
        restore->setObjectName("mirrorRestore");
        row->addWidget(restore);
        row->addStretch();
        auto *cancel = button("Cancel");
        row->addWidget(cancel);
        auto *save = button("Save mirrors", "primary");
        save->setObjectName("mirrorSave");
        row->addWidget(save);
        layout->addLayout(row);
        bool readable = false;
        if (sample) {
            editor->setPlainText("# Sample mirror\nServer = https://example.invalid/$repo/os/$arch\n");
            readable = true;
        } else {
            QFile file("/etc/pacman.d/mirrorlist");
            if (file.open(QIODevice::ReadOnly)) {
                const auto data = file.read(96 * 1024 + 1);
                readable = data.size() <= 96 * 1024 && file.error() == QFile::NoError;
                if (readable) editor->setPlainText(QString::fromUtf8(data));
            }
        }
        if (!readable)
            note->setText("Cannot read the system mirror list, or it exceeds the 96 KiB limit.");
        editor->setReadOnly(!readable);
        geo->setEnabled(readable);
        restore->setEnabled(!sample && QFileInfo::exists("/etc/pacman.d/mirrorlist.pers-store-backup"));
        auto updateSave = [this, save, readable] {
            const auto data = editor->toPlainText().toUtf8();
            save->setEnabled(readable && !data.trimmed().isEmpty() && data.size() <= 96 * 1024);
        };
        connect(editor, &QPlainTextEdit::textChanged, this, updateSave);
        updateSave();
        connect(geo, &QPushButton::clicked, this, [this] {
            const QString server = "Server = https://geo.mirror.pkgbuild.com/$repo/os/$arch";
            auto lines = editor->toPlainText().split('\n');
            lines.removeAll(server);
            lines.prepend(server);
            editor->setPlainText(lines.join('\n'));
        });
        connect(save, &QPushButton::clicked, this, [this] {
            if (QMessageBox::question(this, "Store Settings",
                "Save these mirrors for the entire system?", QMessageBox::Yes | QMessageBox::No,
                QMessageBox::No) == QMessageBox::Yes) {
                operation = "mirrors-save";
                accept();
            }
        });
        connect(restore, &QPushButton::clicked, this, [this] {
            if (QMessageBox::question(this, "Store Settings",
                "Restore the previous system mirror list?", QMessageBox::Yes | QMessageBox::No,
                QMessageBox::No) == QMessageBox::Yes) {
                operation = "mirrors-restore";
                accept();
            }
        });
        connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    }

    QString operation;
    QString payload() const { return operation == "mirrors-save" ? editor->toPlainText() : QString(); }

private:
    QPlainTextEdit *editor;
};

class StoreWindow final : public QWidget {
public:
    explicit StoreWindow(bool sampleMode = false) : sample(sampleMode)
    {
        setWindowTitle("Store");
        using StoreArt::Symbol;
        using StoreArt::glyph;
        const qreal dpr = devicePixelRatioF();
        setMinimumSize(400, 460);
        resize(860, 800);

        const bool dark = palette().color(QPalette::Window).lightness() < 115;
        const QString base = dark ? "#101013" : "#FFFFFF";
        const QString panel = dark ? "#202024" : "#F2F3F7";
        const QString ink = dark ? "#F7F7FA" : "#15161A";
        const QString muted = dark ? "#AEAFB9" : "#666977";
        const QString border = dark ? "#343439" : "#E5E6EB";
        const QString accent = dark ? "#64B1FF" : "#0865D5";
        const QString mild = dark ? "#162B43" : "#EAF3FF";
        const QString onAccent = dark ? "#07142B" : "#FFFFFF";
        setObjectName("store");
        setStyleSheet(QString(R"CSS(
            QWidget#store, QWidget#storeBody, QDialog { background: %1; }
            QWidget { color: %3; font-size: 14px; }
            QLabel { background: transparent; }
            QLabel#title { font-size: 34px; font-weight: 800; }
            QLabel#section { font-size: 22px; font-weight: 700; }
            QLabel#rowTitle { font-size: 16px; font-weight: 650; }
            QLabel#muted { color: %4; font-size: 13px; }
            QLabel#meta { color: %4; font-size: 12px; }
            QLabel#packageIcon { background: %2; border-radius: 14px; font-size: 20px; font-weight: 700; }
            QLineEdit, QPlainTextEdit { background: %2; border: 1px solid transparent; border-radius: 12px; padding: 9px; }
            QLineEdit#search { font-size: 16px; padding: 9px 10px; }
            QLineEdit:focus, QPlainTextEdit:focus { border-color: %6; }
            QPushButton, QToolButton#nav { background: %2; color: %6; border: 1px solid transparent;
                border-radius: 16px; padding: 7px 15px; font-weight: 650; }
            QPushButton:hover { background: %7; }
            QPushButton#primary { background: %6; color: %8; }
            QPushButton#remove { color: %9; }
            QPushButton#refresh { padding: 0; border-radius: 18px; }
            QPushButton#link { background: transparent; padding: 3px 6px; font-weight: 550; border-radius: 8px; }
            QPushButton#link:hover { background: %7; }
            QPushButton#entry { background: transparent; border-radius: 12px; padding: 0; }
            QPushButton#entry:hover { background: %2; }
            QPushButton#entry:pressed, QPushButton:pressed { background: %7; }
            QWidget#separator { background: %5; }
            QFrame#navigation { background: %2; border-radius: 24px; }
            QToolButton#nav { background: transparent; color: %4; border-radius: 19px; padding: 4px 0; font-size: 12px; }
            QToolButton#nav:hover { background: %7; }
            QToolButton#nav:checked { background: %1; color: %6; }
            QPushButton:focus, QToolButton#nav:focus { border-color: %6; }
            QPushButton:disabled { color: %4; background: %2; }
            QScrollArea { border: 0; background: transparent; }
            QScrollBar:vertical { width: 8px; background: transparent; }
            QScrollBar::handle:vertical { background: %5; min-height: 32px; border-radius: 3px; }
            QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
            QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }
            QProgressBar { border: 0; background: %7; border-radius: 3px; height: 6px; }
            QProgressBar::chunk { background: %6; border-radius: 3px; }
        )CSS").arg(base, panel, ink, muted, border, accent, mild, onAccent, dark ? "#FF827F" : "#C52934"));

        auto *outer = new QHBoxLayout(this);
        outer->setContentsMargins(0, 0, 0, 0);
        auto *column = new QWidget;
        column->setMaximumWidth(1050);
        outer->addWidget(column);
        auto *root = new QVBoxLayout(column);
        root->setContentsMargins(22, 16, 22, 14);
        root->setSpacing(12);
        auto *header = new QHBoxLayout;
        header->setSpacing(10);
        auto *logo = label({});
        logo->setPixmap(glyph(Symbol::Bag, accent, 35, dpr));
        header->addWidget(logo);
        header->addWidget(label("Store", "title"));
        status = label("Reading local packages…", "meta", true);
        status->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        header->addWidget(status, 1);
        refresh = button({}, "refresh");
        refresh->setFixedSize(36, 36);
        refresh->setAccessibleName("Refresh catalog");
        refresh->setToolTip("Refresh catalog");
        refresh->setIcon(QIcon(glyph(Symbol::Refresh, accent, 22, dpr)));
        refresh->setIconSize(QSize(22, 22));
        header->addWidget(refresh);
        auto *settingsButton = button("Settings");
        settingsButton->setObjectName("storeSettings");
        settingsButton->setToolTip("Store settings and package mirrors");
        header->addWidget(settingsButton);
        connect(settingsButton, &QPushButton::clicked, this, [this] { openSettings(); });
        root->addLayout(header);
        driverNotice = button("NVIDIA GPU detected · View drivers");
        driverNotice->setObjectName("driverNotice");
        driverNotice->hide();
        root->addWidget(driverNotice);
        connect(driverNotice, &QPushButton::clicked, this, [this] { openDrivers(); });

        searchField = new QLineEdit;
        searchField->setObjectName("search");
        searchField->setClearButtonEnabled(true);
        searchField->setAccessibleName("Search packages");
        searchField->addAction(QIcon(glyph(Symbol::Search, muted, 20, dpr)), QLineEdit::LeadingPosition);
        auto *find = new QShortcut(QKeySequence::Find, this);
        connect(find, &QShortcut::activated, this, [this] {
            searchField->setFocus();
            searchField->selectAll();
        });
        root->addWidget(searchField);
        if (!sample && QFileInfo::exists("/run/archiso/bootmnt"))
            root->addWidget(label("Live session · Package changes may be lost after reboot.", "muted", true));

        scroll = new QScrollArea;
        scroll->setWidgetResizable(true);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        root->addWidget(scroll, 1);

        auto *navFrame = new QFrame;
        navFrame->setObjectName("navigation");
        auto *nav = new QHBoxLayout(navFrame);
        nav->setContentsMargins(5, 5, 5, 5);
        nav->setSpacing(2);
        const QStringList names{"Discover", "Search", "Installed", "Updates"};
        const QList<Symbol> icons{Symbol::Discover, Symbol::Search, Symbol::Installed, Symbol::Updates};
        for (int i = 0; i < names.size(); ++i) {
            auto *b = new QToolButton;
            b->setText(names[i]);
            b->setObjectName("nav");
            b->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
            b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
            b->setCursor(Qt::PointingHandCursor);
            b->setCheckable(true);
            b->setFocusPolicy(Qt::StrongFocus);
            QIcon icon;
            icon.addPixmap(glyph(icons[i], muted, 21, dpr), QIcon::Normal, QIcon::Off);
            icon.addPixmap(glyph(icons[i], accent, 21, dpr), QIcon::Normal, QIcon::On);
            b->setIcon(icon);
            b->setIconSize(QSize(21, 21));
            navigation << b;
            nav->addWidget(b, 1);
            connect(b, &QToolButton::clicked, this, [this, i] { selectPage(i); });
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
            scanDrivers();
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
        // Test the actual widget bounds. A successful grab alone can hide a clipped row.
        const auto initialSize = size();
        for (const auto &dimensions : {initialSize, QSize(400, 650)}) {
            resize(dimensions);
            for (int i = 0; i < navigation.size(); ++i) {
                navigation[i]->click();
                // Showing the scroll bar schedules a second layout pass for the tile grid.
                QApplication::processEvents();
                QCoreApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
                QApplication::processEvents();
                if (page != i || grab().isNull() || scroll->horizontalScrollBar()->maximum()) return false;
                auto *body = scroll->widget();
                const auto entries = body->findChildren<QPushButton *>("entry");
                if (entries.isEmpty()) return false;
                for (auto *entry : entries) {
                    for (auto *child : entry->findChildren<QLabel *>())
                        if (!entry->rect().contains(child->geometry())) return false;
                }
                if (i != 0) continue;
                auto tiles = body->findChildren<QPushButton *>("collection");
                if (tiles.size() != collections.size() || entries.size() != 3) return false;
                QSet<int> columns;
                for (auto *tile : tiles) {
                    if (tile->height() < 100) return false;
                    columns.insert(tile->x());
                }
                if (columns.size() != (width() < 660 ? 2 : 3)) return false;
                auto *more = body->findChild<QPushButton *>("link");
                if (!more) return false;
                more->click();
                if (scroll->widget()->findChildren<QPushButton *>("entry").size() != 7) return false;
                expanded = false;
                auto *tile = scroll->widget()->findChild<QPushButton *>("collection");
                if (!tile) return false;
                tile->click();
                if (page != 1 || category < 0 || scroll->widget()->findChildren<QPushButton *>("entry").isEmpty())
                    return false;
            }
        }
        resize(initialSize);
        selectPage(0);
        MirrorSettingsDialog settings(this, true);
        auto *editor = settings.findChild<QPlainTextEdit *>("mirrorEditor");
        auto *geo = settings.findChild<QPushButton *>("mirrorGeo");
        auto *save = settings.findChild<QPushButton *>("mirrorSave");
        if (!findChild<QPushButton *>("storeSettings") || !editor || !geo || !save)
            return false;
        geo->click();
        geo->click();
        if (editor->toPlainText().count("https://geo.mirror.pkgbuild.com/") != 1 ||
            !editor->toPlainText().contains("example.invalid") || !save->isEnabled()) return false;
        editor->clear();
        if (save->isEnabled() || !settings.findChild<QPushButton *>("nvidiaSettings") ||
            !findChild<QPushButton *>("driverNotice")) return false;
        const QJsonObject sampleGpu = QJsonDocument::fromJson(R"JSON({
            "devices":[{"name":"GeForce RTX 4060","id":"2882","driver":"nouveau","supported":true}],
            "packages":["extra/nvidia-utils","extra/nvidia-open"],"installed":false,"reason":""
        })JSON").object();
        return driverSummary(sampleGpu).contains("GeForce RTX 4060") &&
            driverSummary(sampleGpu).contains("nouveau") &&
            driverSummary(sampleGpu).contains("extra/nvidia-open");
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
    QPushButton *driverNotice;
    QJsonObject driverInfo;
    bool driverScanning = false;
    bool driverScanned = false;
    QLabel *status;
    QScrollArea *scroll;
    QList<QToolButton *> navigation;
    bool expanded = false;
    bool refreshAfterSettings = false;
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
                if (refreshAfterSettings && !busy) {
                    refreshAfterSettings = false;
                    refreshMirrors();
                }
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

    QString driverSummary(const QJsonObject &info) const
    {
        QStringList lines;
        for (const auto &entry : info.value("devices").toArray()) {
            const auto gpu = entry.toObject();
            lines << gpu.value("name").toString() + " · PCI 10de:" + gpu.value("id").toString()
                + " · Active driver: " + gpu.value("driver").toString();
        }
        if (lines.isEmpty()) lines << "No NVIDIA display GPU detected.";
        const auto reason = info.value("reason").toString();
        if (!reason.isEmpty()) lines << reason;
        QStringList targets;
        for (const auto &entry : info.value("packages").toArray()) targets << entry.toString();
        if (!targets.isEmpty()) {
            lines << (info.value("installed").toBool() ? "Recommended packages are installed."
                                                        : "Recommended driver packages:");
            lines << targets.join(", ");
        }
        return lines.join("\n\n");
    }

    void scanDrivers()
    {
        if (sample || driverScanning) return;
        driverScanning = true;
        readCommand(this, "/usr/bin/python3", {"-I", "/usr/share/pers/store-nvidia.py", "--detect"},
                    commandEnvironment(), [this](Result result) {
            driverScanning = false;
            driverScanned = true;
            const auto document = QJsonDocument::fromJson(result.output.toUtf8());
            driverInfo = document.isObject() && result.code == 0 ? document.object()
                : QJsonObject{{"reason", "GPU detection failed: " + result.error.trimmed()}};
            const auto devices = driverInfo.value("devices").toArray();
            driverNotice->setVisible(!devices.isEmpty());
            driverNotice->setText(driverInfo.value("installed").toBool()
                ? "NVIDIA driver installed · View drivers" : "NVIDIA GPU detected · View drivers");
        });
    }

    void openDrivers()
    {
        if (!driverScanned || driverScanning) {
            scanDrivers();
            QMessageBox::information(this, "NVIDIA drivers", "Detecting your graphics hardware. Try again shortly.");
            return;
        }
        QDialog dialog(this);
        dialog.setWindowTitle("NVIDIA drivers");
        dialog.resize(540, 340);
        auto *layout = new QVBoxLayout(&dialog);
        layout->addWidget(label("NVIDIA drivers", "section"));
        layout->addWidget(label(driverSummary(driverInfo), nullptr, true));
        layout->addWidget(label("Uses signed Arch repository packages. Installation includes a full system "
            "upgrade and requires administrator approval. Reboot after installation.", "muted", true));
        layout->addStretch();
        auto *actions = new QHBoxLayout;
        auto *rescan = button("Detect again");
        auto *close = button("Close");
        auto *install = button("Download & install", "primary");
        install->setEnabled(!busy && !driverInfo.value("packages").toArray().isEmpty());
        if (busy) install->setToolTip("Wait for the catalog refresh to finish.");
        actions->addWidget(rescan);
        actions->addStretch();
        actions->addWidget(close);
        actions->addWidget(install);
        layout->addLayout(actions);
        connect(close, &QPushButton::clicked, &dialog, &QDialog::reject);
        connect(rescan, &QPushButton::clicked, &dialog, [this, &dialog] { scanDrivers(); dialog.reject(); });
        connect(install, &QPushButton::clicked, &dialog, &QDialog::accept);
        if (dialog.exec() != QDialog::Accepted || busy) return;
        if (QMessageBox::question(this, "NVIDIA drivers",
            "Download and install the recommended NVIDIA driver? This performs a full system upgrade. "
            "Save your work before continuing and reboot after installation.",
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes || busy) return;
        TransactionDialog transaction(this, "nvidia-install", {});
        transaction.exec();
        scanDrivers();
        if (transaction.succeeded())
            QMessageBox::information(this, "NVIDIA drivers", "Driver transaction completed. Reboot to load the new driver.");
        mirrorStatus.clear();
        loadSnapshot("Reloading installed packages…", [this] { refreshMirrors(); });
    }

    void openSettings()
    {
        if (sample) return;
        MirrorSettingsDialog settings(this);
        if (settings.exec() != QDialog::Accepted) return;
        if (settings.operation == "nvidia") {
            openDrivers();
            return;
        }
        TransactionDialog transaction(this, settings.operation, settings.payload());
        transaction.exec();
        if (!transaction.succeeded()) return;
        // An existing isolated catalog refresh may still be using the old mirrors.
        // Queue one more refresh without touching the live system sync database.
        if (busy) refreshAfterSettings = true;
        else refreshMirrors();
    }

    void selectPage(int index)
    {
        debounce.stop();
        page = index;
        category = -1;
        limit = batchSize;
        if (index != 1) searchField->clear();
        searchField->setPlaceholderText(index == 2 ? "Search installed packages" :
            index == 3 ? "Search available updates" : "Search apps, games and packages");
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
        layout->setSpacing(8);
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
        layout->setContentsMargins(22, 22, 22, 22);
        layout->setSpacing(16);
        auto *heading = new QHBoxLayout;
        heading->addWidget(packageIcon(pkg));
        auto *text = new QVBoxLayout;
        text->addWidget(label(displayName(pkg), "section", true));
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
        if (!pkg.installed.isEmpty()) add("Remove", "remove", "remove");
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

    void packageRow(QVBoxLayout *layout, const Package &pkg, bool first)
    {
        if (!first) {
            auto *line = new QWidget;
            line->setObjectName("separator");
            line->setFixedHeight(1);
            auto *divider = new QHBoxLayout;
            divider->setContentsMargins(74, 0, 0, 0);
            divider->addWidget(line);
            layout->addLayout(divider);
        }
        auto *row = new QHBoxLayout;
        row->setSpacing(10);
        row->setContentsMargins(0, 0, 6, 0);
        // Keep details and the package action as separate keyboard targets.
        auto *entry = button({}, "entry");
        entry->setMinimumHeight(page == 0 ? 62 : 70);
        entry->setAccessibleName("Details for " + pkg.name);
        entry->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        auto *inner = new QHBoxLayout(entry);
        inner->setContentsMargins(5, 4, 5, 4);
        inner->setSpacing(14);
        inner->addWidget(packageIcon(pkg));
        auto *text = new QVBoxLayout;
        text->setSpacing(page == 0 ? 3 : 1);
        text->setAlignment(Qt::AlignVCenter);
        text->addWidget(new ElidedLabel(displayName(pkg), "rowTitle"));
        text->addWidget(new ElidedLabel(pkg.description.isEmpty() ? pkg.name : pkg.description, "muted"));
        QString meta = pkg.repo.isEmpty() ? "Local package" : pkg.repo + " · " + pkg.version;
        if (!pkg.update.isEmpty()) meta = pkg.installed + " → " + pkg.update + " · " + pkg.repo;
        else if (!pkg.installed.isEmpty()) meta += " · Installed " + pkg.installed;
        if (page != 0) text->addWidget(new ElidedLabel(meta, "meta"));
        entry->setAccessibleDescription(pkg.description + " · " + meta);
        inner->addLayout(text, 1);
        connect(entry, &QPushButton::clicked, this, [this, pkg] { details(pkg); });
        row->addWidget(entry, 1);
        const bool install = pkg.installed.isEmpty() && !pkg.repo.isEmpty();
        const bool remove = page == 2 && !pkg.installed.isEmpty();
        auto *action = button(install ? "Get" : remove ? "Remove" : "Details", remove ? "remove" : "action");
        action->setMinimumSize(84, 32);
        action->setAccessibleName((install ? "Install " : remove ? "Remove " : "Details for ") + pkg.name);
        action->setToolTip(install ? "Install " + pkg.name : meta);
        connect(action, &QPushButton::clicked, this, [this, pkg, install, remove] {
            if (install || remove) transact(install ? "install" : "remove", pkg);
            else details(pkg);
        });
        row->addWidget(action);
        layout->addLayout(row);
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
        for (int i = 0; i < shown; ++i) packageRow(layout, items[i], i == 0);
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
        const QStringList suggestions{"firefox", "libreoffice-fresh", "gimp", "vlc", "krita", "qtcreator", "supertuxkart"};
        QList<Package> picks;
        for (const auto &name : suggestions) {
            const auto found = std::find_if(packages.cbegin(), packages.cend(), [&](const Package &pkg) {
                return pkg.name == name && !pkg.repo.isEmpty();
            });
            if (found != packages.cend()) picks << *found;
        }
        if (!picks.isEmpty()) {
            auto *heading = new QHBoxLayout;
            heading->addWidget(label("Suggested", "section"), 1);
            if (picks.size() > 3) {
                auto *more = button(expanded ? "Show less" : "See all", "link");
                connect(more, &QPushButton::clicked, this, [this] {
                    expanded = !expanded;
                    render();
                });
                heading->addWidget(more);
            }
            layout->addLayout(heading);
            for (int i = 0; i < picks.size() && (expanded || i < 3); ++i)
                packageRow(layout, picks[i], i == 0);
            layout->addSpacing(8);
        } else if (remote.isEmpty() && !busy) {
            layout->addWidget(label("Refresh the catalog to discover software.", "muted"));
        }
        layout->addWidget(label("Browse", "section"));
        auto *grid = new StoreArt::Grid;
        for (int i = 0; i < collections.size(); ++i) {
            const auto &c = collections[i];
            auto *tile = new StoreArt::Tile(c.title, c.art, c.start, c.end);
            tile->setToolTip(c.subtitle);
            tile->setAccessibleDescription(c.subtitle);
            connect(tile, &QPushButton::clicked, this, [this, i] {
                debounce.stop();
                searchField->clear();
                page = 1;
                category = i;
                limit = batchSize;
                render();
            });
            grid->add(tile);
        }
        layout->addWidget(grid);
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
                    auto *all = button("All packages", "link");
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
    // Match the desktop entry on Wayland and provide the same icon on X11.
    QIcon fallback;
    for (int size : {16, 24, 32, 48, 64, 128, 256})
        fallback.addPixmap(StoreArt::glyph(StoreArt::Symbol::Bag, "#2471ed", size, 1));
    app.setWindowIcon(QIcon::fromTheme("pers-store", fallback));
    if (QCoreApplication::arguments().contains("--self-test")) {
        StoreWindow window(true);
        window.show();
        return window.test() ? 0 : 1;
    }
    StoreWindow window;
    window.show();
    return app.exec();
}
