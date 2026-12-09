#include <QApplication>
#include <QCloseEvent>
#include <QDesktopServices>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QList>
#include <QMessageBox>
#include <QPixmap>
#include <QProcess>
#include <QPushButton>
#include <QStackedWidget>
#include <QScrollArea>
#include <QTextEdit>
#include <QUrl>
#include <QVBoxLayout>
#include <QWidget>
#include <iostream>

namespace {
constexpr auto liveMedia = "/run/archiso/bootmnt";
constexpr auto installer = "/usr/local/bin/pers-calamares-root";
constexpr auto website = "https://persos.top/";
constexpr auto organisation = "https://github.com/PersOS-Projects";

struct Project {
    QString tag;
    QString name;
    QString blurb;
    QString href;
};

QList<Project> projects() {
    return {
        {QStringLiteral("FOR GAMERS"), QStringLiteral("Afterburner"),
            QStringLiteral("System tuning built for gamers."),
            QStringLiteral("https://github.com/PersOS-Projects/Pers-Afterburner")},
        {QStringLiteral("FOR TERMINAL PEOPLE"), QStringLiteral("spotify-terminal-lyrics"),
            QStringLiteral("Synced lyrics inside your terminal."),
            QStringLiteral("https://github.com/PersOS-Projects/spotify-terminal-lyrics")},
    };
}

class Welcome final : public QWidget {
public:
    Welcome() {
        setWindowTitle("Pers OS Setup");
        setObjectName("welcome");
        setLayoutDirection(Qt::LeftToRight);
        setMinimumSize(780, 560);
        resize(900, 600);
        setStyleSheet(R"(
            QDialog { background: #0A0D12; color: #F4F7FA; }
            QWidget#welcome { background: #0A0D12; color: #F4F7FA; }
            QStackedWidget { background: transparent; }
            QLabel { color: #F4F7FA; background: transparent; }
            QLabel#brand { font-size: 20px; font-weight: 700; }
            QLabel#title { font-size: 33px; font-weight: 700; color: #FFFFFF; }
            QLabel#subtitle { font-size: 14px; color: #A9B6C6; }
            QLabel#eyebrow { color: #6EE7A8; font-size: 11px; font-weight: 700; }
            QLabel#cardTitle { font-size: 15px; font-weight: 600; color: #F4F7FA; }
            QLabel#body { font-size: 13px; color: #A9B6C6; }
            QLabel#note { font-size: 12px; color: #7E8C9C; }
            QLabel#status { font-size: 12px; color: #A9B6C6; }
            QLabel#projectTag { color: #6EE7A8; font-size: 10px; font-weight: 700; }
            QLabel#projectName { font-size: 16px; font-weight: 600; color: #F4F7FA; }
            QLabel#href { font-size: 11px; color: #7E8C9C; }
            QFrame#rail { background: #0C1118; border: none; border-right: 1px solid #1B2431; }
            QFrame#card { background: #111821; border: 1px solid #223041; border-radius: 6px; }
            QFrame#project { background: #111821; border: 1px solid #223041; border-radius: 6px; }
            QPushButton { color: #DCE6F0; background: transparent; border: 1px solid #35455A;
                padding: 10px 16px; border-radius: 6px; font-size: 13px; font-weight: 600; }
            QPushButton:hover { background: #121B25; border-color: #6EE7A8; }
            QPushButton:focus { border: 2px solid #9DF1C4; padding: 9px 15px; }
            QPushButton#primary { background: #6EE7A8; color: #07130C; border-color: #6EE7A8; font-weight: 700; }
            QPushButton#primary:hover { background: #8CF0BC; border-color: #8CF0BC; }
            QPushButton#primary:pressed { background: #57D493; }
            QPushButton#primary:focus { border: 2px solid #E4FFF1; padding: 9px 15px; }
            QPushButton#primary:disabled { background: #1A232E; color: #6B7A8A; border-color: #2A3847; }
            QPushButton:disabled { background: #141B24; color: #6B7A8A; border-color: #253140; }
            QPushButton#nav { text-align: left; background: transparent; border: 1px solid transparent;
                border-left: 2px solid transparent; border-radius: 4px; padding: 9px 12px;
                font-weight: 500; color: #A9B6C6; }
            QPushButton#nav:hover { background: #111821; color: #F4F7FA; }
            QPushButton#nav:checked { background: #121B25; border-color: #223041;
                border-left: 2px solid #6EE7A8; color: #F4F7FA; }
            QPushButton#nav:focus { border: 2px solid #9DF1C4; border-left: 2px solid #6EE7A8;
                padding: 9px 12px; }
            QPushButton#quiet { background: transparent; border: none; padding: 4px 0; color: #6EE7A8;
                font-size: 12px; font-weight: 600; text-align: left; }
            QPushButton#quiet:hover { color: #A6F5CC; }
            QPushButton#quiet:focus { border: 1px solid #9DF1C4; border-radius: 4px; padding: 3px 8px; }
            QPushButton#quiet:disabled { color: #6B7A8A; }
            QPushButton#projectLink { background: transparent; border: none; padding: 4px 0;
                color: #6EE7A8; font-size: 12px; font-weight: 600; text-align: left; }
            QPushButton#projectLink:hover { color: #A6F5CC; }
            QPushButton#projectLink:focus { border: 1px solid #9DF1C4; border-radius: 4px;
                padding: 3px 8px; }
            QScrollArea { border: none; background: transparent; }
            QScrollArea > QWidget > QWidget { background: transparent; }
            QScrollBar:vertical { background: transparent; width: 10px; margin: 0; }
            QScrollBar::handle:vertical { background: #263445; border-radius: 5px; min-height: 28px; }
            QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
            QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }
            QTextEdit { background: #0C1118; color: #DCE6F0; border: 1px solid #35455A; padding: 10px; }
        )");

        auto *root = new QHBoxLayout(this);
        root->setContentsMargins(0, 0, 0, 0);
        root->setSpacing(0);
        auto *rail = new QFrame;
        rail->setObjectName("rail");
        rail->setFixedWidth(232);
        auto *side = new QVBoxLayout(rail);
        side->setContentsMargins(22, 26, 22, 22);
        side->setSpacing(8);
        auto *logo = new QLabel;
        const QPixmap mark("/usr/share/pixmaps/pers-linux.png");
        if (!mark.isNull())
            logo->setPixmap(mark.scaled(64, 64, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        logo->setAccessibleName("Pers OS logo");
        side->addWidget(logo);
        side->addWidget(label("Pers OS", "brand"));
        side->addWidget(label("SETUP & INFORMATION", "eyebrow"));
        side->addSpacing(26);
        home_.setObjectName("nav");
        about_.setObjectName("nav");
        home_.setCheckable(true);
        about_.setCheckable(true);
        side->addWidget(&home_);
        side->addWidget(&about_);
        side->addStretch();
        side->addWidget(label("Arch Linux based\nVersion " + appVersion(), "note"));
        side->addWidget(label(available() ? "Live session" : "Installed session", "eyebrow"));
        root->addWidget(rail);
        // Parent-owned container: member buttons must be destroyed before
        // Qt deletes their containing pages in QWidget's base destructor.
        pages_ = new QStackedWidget(this);
        root->addWidget(pages_, 1);

        auto *home = new QWidget;
        auto *content = new QVBoxLayout(home);
        content->setContentsMargins(30, 26, 30, 22);
        content->setSpacing(0);
        content->addWidget(label(available() ? "PERSOS · LIVE SESSION" : "PERSOS · INSTALL COMPLETE", "eyebrow"));
        content->addSpacing(10);
        title_ = label(available() ? "Try Pers OS. Install when you're ready."
                                   : "Your machine is ready. Pick a path.", "title");
        content->addWidget(title_);
        content->addSpacing(12);
        auto *body = label(available()
            ? QStringLiteral("PersOS is built in the open at persos.top. Two projects ship on this media — "
                             "one for gamers, one for people who live in a terminal.")
            : QStringLiteral("PersOS is built in the open at persos.top. Two projects ship alongside this "
                             "install — one for gamers, one for people who live in a terminal."), "subtitle");
        body->setMaximumWidth(560);
        content->addWidget(body);
        content->addSpacing(22);

        site_.setObjectName(available() ? "site" : "primary");
        site_.setCursor(Qt::PointingHandCursor);
        site_.setProperty("href", QString::fromLatin1(website));
        site_.setToolTip(QString::fromLatin1(website));
        install_.setObjectName(available() ? "primary" : "install");
        install_.setVisible(available());
        try_.setText(available() ? "Continue live session" : "Continue to desktop");
        auto *actions = new QHBoxLayout;
        actions->setSpacing(10);
        actions->addWidget(&install_);
        actions->addWidget(&site_);
        actions->addWidget(&try_);
        actions->addStretch();
        content->addLayout(actions);
        content->addSpacing(14);
        status_.setObjectName("status");
        status_.setWordWrap(true);
        content->addWidget(&status_);
        details_.setObjectName("quiet");
        details_.setEnabled(false);
        details_.setVisible(false);
        content->addWidget(&details_, 0, Qt::AlignLeft);
        content->addSpacing(26);
        content->addWidget(label("EXPLORE THE ECOSYSTEM", "eyebrow"));
        content->addSpacing(12);
        auto *projectsRow = new QHBoxLayout;
        projectsRow->setSpacing(12);
        for (const Project &project : projects()) projectsRow->addWidget(projectCard(project), 1);
        content->addLayout(projectsRow);
        content->addSpacing(10);
        stars_.setObjectName("quiet");
        stars_.setCursor(Qt::PointingHandCursor);
        stars_.setProperty("href", QString::fromLatin1(organisation));
        stars_.setToolTip(QString::fromLatin1(organisation));
        content->addWidget(&stars_, 0, Qt::AlignLeft);
        content->addSpacing(18);
        content->addWidget(label("Back up your files before changing partitions. Installing can erase "
                                 "data on the selected disk.", "note"));
        content->addStretch();
        pages_->addWidget(scroll(home));

        auto *about = new QWidget;
        auto *info = new QVBoxLayout(about);
        info->setContentsMargins(30, 26, 30, 22);
        info->setSpacing(18);
        info->addWidget(label("ABOUT", "eyebrow"));
        info->addWidget(label("Meet Pers OS.", "title"));
        aboutText_ = label(
            "Pers OS is an Arch Linux based distribution built for people who want "
            "to understand their system and shape it around the way they work. "
            "It combines Arch packages with Pers branding, desktop defaults and "
            "a graphical installation experience.", "body");
        info->addWidget(aboutText_);
        info->addWidget(card("Choose what feels right",
            "KDE Plasma · COSMIC · GNOME · Hyprland · XFCE\n"
            "Your desktop and login manager are selected in the installer."));
        info->addWidget(card("Built with open-source projects",
            "Arch Linux provides the package base. Calamares provides the installer. "
            "The welcome app uses C++ and Qt. Each upstream project keeps its own license."));
        info->addWidget(label("Pers OS " + appVersion() + " · Rolling package base\n"
            "Experimental: test in a virtual machine before installing on a primary computer.", "note"));
        info->addStretch();
        auto *websiteButton = new QPushButton("Visit persos.top");
        websiteButton->setCursor(Qt::PointingHandCursor);
        connect(websiteButton, &QPushButton::clicked, this, [] {
            QDesktopServices::openUrl(QUrl(QString::fromLatin1(website)));
        });
        info->addWidget(websiteButton, 0, Qt::AlignLeft);
        pages_->addWidget(scroll(about));

        connect(&home_, &QPushButton::clicked, this, [this] { page(0); });
        connect(&about_, &QPushButton::clicked, this, [this] { page(1); });
        connect(&try_, &QPushButton::clicked, this, &QWidget::close);
        connect(&install_, &QPushButton::clicked, this, [this] { launch(); });
        connect(&details_, &QPushButton::clicked, this, [this] { showDetails(); });
        connect(&site_, &QPushButton::clicked, this, [] {
            QDesktopServices::openUrl(QUrl(QString::fromLatin1(website)));
        });
        connect(&stars_, &QPushButton::clicked, this, [] {
            QDesktopServices::openUrl(QUrl(QString::fromLatin1(organisation)));
        });
        process_.setProcessChannelMode(QProcess::MergedChannels);
        connect(&process_, &QProcess::readyReadStandardOutput, this, [this] { collectOutput(); });
        connect(&process_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
            if (error == QProcess::FailedToStart) {
                record("Launcher error: " + process_.errorString() + "\n");
                finish("The installer could not start. Open details for the error and log location.");
            }
        });
        connect(&process_, &QProcess::finished, this, [this](int code, QProcess::ExitStatus exit) {
            collectOutput();
            record(QString("Installer exit code: %1; crashed: %2\n")
                .arg(code).arg(exit == QProcess::CrashExit ? "yes" : "no"));
            finish(code == 0 && exit == QProcess::NormalExit
                ? "The installer has closed. Review its final screen to confirm installation completed."
                : QString("The installer stopped (exit code %1). Open details to see what happened.").arg(code));
        });
        install_.setEnabled(available());
        status_.setText(available() ? "Ready when you are. No changes are made until you confirm them in the installer."
            : "Boot the Pers OS live ISO to install. Everything here stays read-only until you do.");
        page(0);
    }

    bool selfTest() {
        page(1);
        const bool about = pages_->currentIndex() == 1 && about_.isChecked() &&
            aboutText_->text().contains("Arch Linux based");
        page(0);
        const auto catalogue = projects();
        const auto links = findChildren<QPushButton *>("projectLink");
        bool ecosystem = links.size() == catalogue.size();
        for (const Project &project : catalogue) {
            bool found = false;
            for (auto *link : links)
                found = found || link->property("href").toString() == project.href;
            ecosystem = ecosystem && found;
        }
        return about && pages_->currentIndex() == 0 && home_.isChecked() &&
            title_->text() == (available() ? "Try Pers OS. Install when you're ready."
                                           : "Your machine is ready. Pick a path.") &&
            !appVersion().isEmpty() &&
            install_.isEnabled() == available() && !details_.isEnabled() &&
            site_.property("href").toString() == website &&
            stars_.property("href").toString() == organisation && ecosystem;
    }

protected:
    void closeEvent(QCloseEvent *event) override {
        if (process_.state() != QProcess::NotRunning) {
            QMessageBox::information(this, "Installer is running",
                "Complete or cancel the installation in Calamares before closing this window.");
            event->ignore();
        } else {
            QWidget::closeEvent(event);
        }
    }

private:
    static QScrollArea *scroll(QWidget *widget) {
        auto *area = new QScrollArea;
        area->setWidgetResizable(true);
        area->setFrameShape(QFrame::NoFrame);
        area->setWidget(widget);
        return area;
    }
    static QString appVersion() { return QApplication::applicationVersion(); }
    static QLabel *label(const QString &text, const char *name) {
        auto *item = new QLabel(text);
        item->setObjectName(QString::fromLatin1(name));
        item->setWordWrap(true);
        item->setTextFormat(Qt::PlainText);
        return item;
    }
    static QFrame *card(const QString &title, const QString &body) {
        auto *frame = new QFrame;
        frame->setObjectName("card");
        auto *layout = new QVBoxLayout(frame);
        layout->setContentsMargins(18, 16, 18, 16);
        layout->setSpacing(8);
        layout->addWidget(label(title, "cardTitle"));
        layout->addWidget(label(body, "body"));
        return frame;
    }
    QFrame *projectCard(const Project &project) {
        auto *card = new QFrame;
        card->setObjectName("project");
        auto *layout = new QVBoxLayout(card);
        layout->setContentsMargins(16, 14, 16, 14);
        layout->setSpacing(6);
        layout->addWidget(label(project.tag, "projectTag"));
        layout->addWidget(label(project.name, "projectName"));
        layout->addWidget(label(project.blurb, "body"));
        layout->addWidget(label(project.href.mid(8), "href"));
        layout->addStretch();
        auto *open = new QPushButton("View on GitHub");
        open->setObjectName("projectLink");
        open->setCursor(Qt::PointingHandCursor);
        open->setProperty("href", project.href);
        open->setAccessibleName("View " + project.name + " on GitHub");
        open->setToolTip(project.href);
        const QString href = project.href;
        connect(open, &QPushButton::clicked, this, [href] {
            QDesktopServices::openUrl(QUrl(href));
        });
        layout->addWidget(open, 0, Qt::AlignLeft);
        return card;
    }
    static bool available() {
        return QDir(liveMedia).exists() && QFileInfo(installer).isExecutable() &&
            QFileInfo("/usr/bin/calamares").isExecutable() && QFileInfo("/usr/bin/pkexec").isExecutable();
    }
    void page(int index) {
        pages_->setCurrentIndex(index);
        home_.setChecked(index == 0);
        about_.setChecked(index == 1);
    }
    void record(const QString &text) {
        output_ += text;
        if (output_.size() > 65536) output_ = output_.right(65536);
        if (!logPath_.isEmpty()) {
            QFile log(logPath_);
            if (log.open(QIODevice::WriteOnly | QIODevice::Append)) log.write(text.toUtf8());
        }
    }
    void collectOutput() { record(QString::fromUtf8(process_.readAllStandardOutput())); }
    void finish(const QString &message) {
        install_.setEnabled(available());
        try_.setEnabled(true);
        details_.setEnabled(true);
        details_.setVisible(true);
        status_.setText(message);
    }
    void showDetails() {
        QDialog dialog(this);
        dialog.setWindowTitle("Installation details");
        dialog.resize(720, 440);
        auto *layout = new QVBoxLayout(&dialog);
        auto *path = new QLabel(logPath_.isEmpty()
            ? "The log could not be saved to disk." : "Launcher log: " + logPath_);
        path->setWordWrap(true);
        path->setTextInteractionFlags(Qt::TextSelectableByMouse);
        layout->addWidget(path);
        auto *text = new QTextEdit;
        text->setReadOnly(true);
        text->setPlainText(output_.isEmpty() ? "No launcher output was received." : output_);
        layout->addWidget(text, 1);
        auto *close = new QPushButton("Close");
        connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
        layout->addWidget(close, 0, Qt::AlignRight);
        dialog.exec();
    }
    void launch() {
        if (!available() || process_.state() != QProcess::NotRunning) return;
        install_.setEnabled(false);
        try_.setEnabled(false);
        details_.setEnabled(true);
        details_.setVisible(true);
        output_.clear();
        const QString state = qEnvironmentVariable("XDG_STATE_HOME", QDir::homePath() + "/.local/state")
            + "/pers-installer";
        logPath_ = QDir().mkpath(state) ? state + "/launcher.log" : QString();
        if (!logPath_.isEmpty()) {
            QFile log(logPath_);
            if (log.open(QIODevice::WriteOnly | QIODevice::Truncate))
                log.write("Pers OS installer launcher\n");
            else logPath_.clear();
        }
        status_.setText("The installer is opening. Follow the steps in the Calamares window.");
        process_.start("/usr/bin/pkexec", {QString::fromLatin1(installer)});
    }

    QPushButton home_{"Welcome"}, about_{"About Pers OS"};
    QPushButton install_{"Start installation"}, try_{"Continue to desktop"},
        details_{"View installation details"};
    QPushButton site_{"Continue to persos.top"},
        stars_{"Source, releases and stars at github.com/PersOS-Projects"};
    QStackedWidget *pages_ = nullptr;
    QLabel *title_ = nullptr;
    QLabel *aboutText_ = nullptr;
    QLabel status_;
    QProcess process_;
    QString output_, logPath_;
};
}

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setApplicationName("Pers Welcome");
    app.setApplicationVersion(PERS_VERSION);
    if (app.arguments().contains("--self-test")) {
        bool ok = false;
        {
            Welcome welcome;
            ok = welcome.selfTest();
        } // Exercise full widget destruction before reporting success.
        std::cout << (ok ? "PERS_WELCOME_PASS" : "PERS_WELCOME_FAIL") << std::endl;
        return ok ? 0 : 1;
    }
    Welcome welcome;
    welcome.show();
    return app.exec();
}
