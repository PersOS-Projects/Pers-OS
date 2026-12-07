#include <QApplication>
#include <QCloseEvent>
#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QPixmap>
#include <QProcess>
#include <QPushButton>
#include <QVBoxLayout>
#include <QWidget>
#include <iostream>

namespace {
constexpr auto liveMedia = "/run/archiso/bootmnt";
constexpr auto installer = "/usr/local/bin/pers-calamares-root";

class Welcome final : public QWidget {
public:
    Welcome() {
        setWindowTitle("Pers Linux");
        setLayoutDirection(Qt::LeftToRight);
        setObjectName("welcome");
        resize(660, 480);
        setStyleSheet(R"(
            QWidget#welcome { background: qlineargradient(x1:0,y1:0,x2:1,y2:1,
                stop:0 #081810, stop:1 #183c2b); }
            QLabel { color: #eef9ef; background: transparent; }
            QLabel#name { font-size: 34px; font-weight: 700; }
            QLabel#version { color: #9af4a5; font-size: 15px; }
            QLabel#description { color: #e8f4eb; font-size: 16px; }
            QLabel#status { color: #a7c7b1; font-size: 14px; }
            QPushButton { padding: 12px 18px; border-radius: 9px;
                color: #e8f4eb; background: #234b34; border: 1px solid #416747; font-size: 15px; }
            QPushButton#install { background: #87e28a; color: #092012; font-weight: 700; }
            QPushButton:hover, QPushButton:focus { border: 1px solid #d8f8d3; }
            QPushButton:disabled { background: #384b3b; color: #a8b8ae; }
        )");

        auto *root = new QVBoxLayout(this);
        root->setContentsMargins(36, 32, 36, 24);
        root->setSpacing(10);

        auto *logo = centeredLabel(root, {}, "logo");
        const QPixmap mark("/usr/share/pixmaps/pers-linux.png");
        if (!mark.isNull())
            logo->setPixmap(mark.scaled(88, 88, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        logo->setAccessibleName("Pers Linux logo");
        centeredLabel(root, "Pers Linux", "name");
        centeredLabel(root, QApplication::applicationVersion(), "version");

        root->addStretch();
        auto *description = centeredLabel(root,
            "Install Pers Linux to set up your desktop, disk, and user account. "
            "Back up important data before changing partitions.", "description");
        description->setMaximumWidth(440);
        description->setWordWrap(true);
        root->setAlignment(description, Qt::AlignHCenter);
        root->addStretch();

        auto *buttons = new QHBoxLayout;
        buttons->setSpacing(12);
        install_.setObjectName("install");
        buttons->addWidget(&install_);
        buttons->addWidget(&try_);
        root->addLayout(buttons);
        root->setAlignment(buttons, Qt::AlignHCenter);
        status_.setObjectName("status");
        status_.setAlignment(Qt::AlignCenter);
        status_.setWordWrap(true);
        root->addWidget(&status_);

        connect(&try_, &QPushButton::clicked, this, &QWidget::close);
        connect(&install_, &QPushButton::clicked, this, [this] { launch(); });
        connect(&process_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
            if (error == QProcess::FailedToStart)
                finish("Could not launch the installer.");
        });
        connect(&process_, &QProcess::finished, this, [this](int code, QProcess::ExitStatus exit) {
            finish(code == 0 && exit == QProcess::NormalExit
                ? "Installer closed." : "Installer cancelled or returned an error.");
        });
        install_.setEnabled(available());
        if (!available())
            status_.setText("Installation is available only in the live session.");
    }

    bool selfTest() const {
        return layoutDirection() == Qt::LeftToRight &&
            findChild<QLabel *>("name")->text() == "Pers Linux" &&
            findChild<QLabel *>("version")->text() == QApplication::applicationVersion() &&
            install_.text() == "Install Pers Linux" &&
            try_.text() == "Try without installing" &&
            findChildren<QPushButton *>().size() == 2 &&
            install_.isEnabled() == available();
    }

protected:
    void closeEvent(QCloseEvent *event) override {
        if (process_.state() != QProcess::NotRunning)
            event->ignore();
        else
            QWidget::closeEvent(event);
    }

private:
    static QLabel *centeredLabel(QVBoxLayout *layout, const QString &text, const QString &name) {
        auto *label = new QLabel(text);
        label->setObjectName(name);
        label->setAlignment(Qt::AlignCenter);
        layout->addWidget(label);
        return label;
    }

    static bool available() {
        return QDir(liveMedia).exists() && QFileInfo(installer).isExecutable() &&
               QFileInfo("/usr/bin/calamares").isExecutable();
    }

    void finish(const QString &message) {
        install_.setEnabled(available());
        try_.setEnabled(true);
        status_.setText(message);
    }

    void launch() {
        if (!available() || process_.state() != QProcess::NotRunning)
            return;
        install_.setEnabled(false);
        try_.setEnabled(false);
        status_.setText("Launching the installer…");
        process_.start("/usr/bin/pkexec", {QString::fromLatin1(installer)});
    }

    QPushButton install_{"Install Pers Linux"};
    QPushButton try_{"Try without installing"};
    QLabel status_;
    QProcess process_;
};
}

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setApplicationName("Pers Welcome");
    app.setApplicationVersion(PERS_VERSION);
    Welcome welcome;
    if (app.arguments().contains("--self-test")) {
        const bool ok = welcome.selfTest();
        std::cout << (ok ? "PERS_WELCOME_PASS" : "PERS_WELCOME_FAIL") << std::endl;
        return ok ? 0 : 1;
    }
    welcome.show();
    return app.exec();
}
