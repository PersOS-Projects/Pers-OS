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

class Welcome final : public QWidget {
public:
    Welcome() {
        setWindowTitle("Pers OS Setup");
        setObjectName("welcome");
        setLayoutDirection(Qt::LeftToRight);
        setMinimumSize(780, 560);
        resize(900, 600);
        setStyleSheet(R"(
            QDialog { background: #101714; }
            QWidget#welcome { background: #101714; color: #edf4ef; }
            QLabel { color: #edf4ef; background: transparent; }
            QLabel#brand { font-size: 23px; font-weight: 700; }
            QLabel#title { font-size: 31px; font-weight: 700; }
            QLabel#subtitle { font-size: 15px; color: #afc0b5; }
            QLabel#eyebrow { color: #91dca7; font-size: 12px; font-weight: 700; }
            QLabel#cardTitle { font-size: 16px; font-weight: 600; }
            QLabel#body { font-size: 14px; color: #c0cec5; }
            QLabel#status { font-size: 13px; color: #afc0b5; }
            QFrame#rail { background: #17231c; border-radius: 14px; }
            QFrame#card { background: #19251e; border: 1px solid #34463a; border-radius: 12px; }
            QPushButton { color: #dce8df; background: #23332a; border: 1px solid #4a6050;
                padding: 11px 16px; border-radius: 8px; font-size: 14px; }
            QPushButton:hover { background: #2d4435; border-color: #9de3b0; }
            QPushButton:focus { border: 2px solid #bceec8; }
            QPushButton#install { background: #a0e2b2; color: #102217; border-color: #a0e2b2; font-weight: 700; }
            QPushButton:disabled { background: #253029; color: #83948a; border-color: #39483e; }
            QPushButton#nav { text-align: left; background: transparent; border-color: transparent; }
            QPushButton#nav:checked { background: #304c39; border-color: #547b5e; }
            QScrollArea { border: none; background: #101714; }
            QScrollArea > QWidget > QWidget { background: #101714; }
            QTextEdit { background: #101714; color: #e0eee4; border: 1px solid #547b5e; padding: 12px; }
        )");

        auto *root = new QHBoxLayout(this);
        root->setContentsMargins(18, 18, 24, 18);
        root->setSpacing(28);
        auto *rail = new QFrame;
        rail->setObjectName("rail");
        rail->setFixedWidth(210);
        auto *side = new QVBoxLayout(rail);
        side->setContentsMargins(20, 24, 20, 22);
        side->setSpacing(10);
        auto *logo = new QLabel;
        const QPixmap mark("/usr/share/pixmaps/pers-linux.png");
        if (!mark.isNull())
            logo->setPixmap(mark.scaled(66, 66, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        logo->setAccessibleName("Pers OS logo");
        side->addWidget(logo);
        side->addWidget(label("Pers OS", "brand"));
        side->addWidget(label("SETUP & INFORMATION", "eyebrow"));
        side->addSpacing(30);
        home_.setObjectName("nav");
        about_.setObjectName("nav");
        home_.setCheckable(true);
        about_.setCheckable(true);
        side->addWidget(&home_);
        side->addWidget(&about_);
        side->addStretch();
        side->addWidget(label("Arch Linux based\nVersion " + appVersion(), "subtitle"));
        side->addWidget(label(available() ? "Live session" : "Installed session", "eyebrow"));
        root->addWidget(rail);
        // Parent-owned container: member buttons must be destroyed before
        // Qt deletes their containing pages in QWidget's base destructor.
        pages_ = new QStackedWidget(this);
        root->addWidget(pages_, 1);

        auto *home = new QWidget;
        auto *content = new QVBoxLayout(home);
        content->setContentsMargins(0, 20, 0, 10);
        content->setSpacing(18);
        content->addWidget(label("WELCOME TO PERS OS", "eyebrow"));
        title_ = label("Make Linux yours.", "title");
        content->addWidget(title_);
        content->addWidget(label("Choose your desktop. Set up your system.\nMake yourself at home.", "subtitle"));
        content->addSpacing(4);
        content->addWidget(card("Your desktop, your choice",
            "Choose KDE Plasma, COSMIC, GNOME, Hyprland or XFCE during installation."));
        content->addWidget(card("A guided installation",
            "Calamares helps you choose your language, keyboard, disk layout and user account."));
        content->addWidget(label("Back up your files before changing partitions.\nInstalling can erase data on the selected disk.", "body"));
        content->addStretch();
        auto *actions = new QHBoxLayout;
        install_.setObjectName("install");
        actions->addWidget(&install_, 1);
        actions->addWidget(&try_, 1);
        content->addLayout(actions);
        status_.setObjectName("status");
        status_.setWordWrap(true);
        content->addWidget(&status_);
        details_.setEnabled(false);
        content->addWidget(&details_, 0, Qt::AlignLeft);
        pages_->addWidget(scroll(home));

        auto *about = new QWidget;
        auto *info = new QVBoxLayout(about);
        info->setContentsMargins(0, 20, 0, 10);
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
            "Experimental: test in a virtual machine before installing on a primary computer.", "body"));
        info->addStretch();
        auto *website = new QPushButton("Visit persos.top");
        connect(website, &QPushButton::clicked, this, [] {
            QDesktopServices::openUrl(QUrl("https://persos.top/"));
        });
        info->addWidget(website, 0, Qt::AlignLeft);
        pages_->addWidget(scroll(about));

        connect(&home_, &QPushButton::clicked, this, [this] { page(0); });
        connect(&about_, &QPushButton::clicked, this, [this] { page(1); });
        connect(&try_, &QPushButton::clicked, this, &QWidget::close);
        connect(&install_, &QPushButton::clicked, this, [this] { launch(); });
        connect(&details_, &QPushButton::clicked, this, [this] { showDetails(); });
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
            : "Boot the Pers OS live ISO to install. You can still read about Pers OS here.");
        page(0);
    }

    bool selfTest() {
        page(1);
        const bool about = pages_->currentIndex() == 1 && about_.isChecked() &&
            aboutText_->text().contains("Arch Linux based");
        page(0);
        return about && pages_->currentIndex() == 0 && home_.isChecked() &&
            title_->text() == "Make Linux yours." && !appVersion().isEmpty() &&
            install_.isEnabled() == available() && !details_.isEnabled();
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
    QPushButton install_{"Start installation"}, try_{"Continue live session"}, details_{"View installation details"};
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
