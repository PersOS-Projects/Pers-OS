#include <KGlobalAccel>
#include <QAction>
#include <QApplication>
#include <QDialog>
#include <QGridLayout>
#include <QKeySequence>
#include <QLabel>
#include <QLocale>
#include <QProcess>
#include <QPushButton>
#include <QVBoxLayout>
#include <QDebug>
#include <iostream>

namespace {
QDialog *cheatSheet() {
    auto *dialog = new QDialog;
    const bool fa = QLocale::system().language() == QLocale::Persian;
    dialog->setWindowTitle("Pers FastKeys");
    dialog->setLayoutDirection(fa ? Qt::RightToLeft : Qt::LeftToRight);
    dialog->setMinimumWidth(530);
    dialog->setStyleSheet(R"(
        QDialog { background: #10251c; color: #eaf5ed; }
        QLabel { color: #eaf5ed; }
        QLabel#heading { font-size: 26px; font-weight: 700; }
        QLabel#key { padding: 8px; border: 1px solid #477654; border-radius: 7px;
                     background: #203d2b; color: #a9f4b0; font-weight: 600; }
        QPushButton { background: #83dc91; color: #10251c; padding: 10px 24px;
                      border: none; border-radius: 8px; font-weight: 600; }
    )");
    auto *layout = new QVBoxLayout(dialog);
    layout->setContentsMargins(26, 22, 26, 22);
    auto *title = new QLabel(fa ? QStringLiteral("کلیدهای سریع پرش") : QStringLiteral("Pers FastKeys"));
    title->setObjectName("heading");
    layout->addWidget(title);
    auto *description = new QLabel(fa ? QStringLiteral("FastKey همان کلید ویندوز (Super / Meta) است.") :
        QStringLiteral("FastKey is the Windows key (Super / Meta)."));
    description->setWordWrap(true);
    layout->addWidget(description);
    auto *grid = new QGridLayout;
    grid->setSpacing(10);
    struct Row { const char *key; const char *en; const char *fa; };
    const Row rows[] = {
        {"FastKey + K", "Show this cheatsheet", "نمایش راهنمای میانبرها"},
        {"FastKey + W", "Close active window", "بستن پنجره فعال"},
        {"FastKey + Return", "Open Terminal", "باز کردن ترمینال"},
        {"FastKey + B", "Open Firefox", "باز کردن مرورگر"},
        {"FastKey + O", "Overview of windows", "نمای کلی پنجره‌ها"},
        {"FastKey + L", "Lock screen", "قفل صفحه"},
        {"Alt + Tab", "Switch windows", "جابجایی بین پنجره‌ها"},
        {"Alt + F4", "Close active window", "بستن پنجره فعال"}
    };
    int row = 0;
    for (const auto &entry : rows) {
        auto *key = new QLabel(QString::fromUtf8(entry.key));
        key->setLayoutDirection(Qt::LeftToRight);
        key->setObjectName("key");
        grid->addWidget(key, row, 0);
        grid->addWidget(new QLabel(QString::fromUtf8(fa ? entry.fa : entry.en)), row++, 1);
    }
    layout->addLayout(grid);
    auto *done = new QPushButton(fa ? QStringLiteral("بستن") : QStringLiteral("Close"));
    QObject::connect(done, &QPushButton::clicked, dialog, &QDialog::close);
    layout->addWidget(done, 0, Qt::AlignRight);
    return dialog;
}

void launch(const QString &app) {
    if (!QProcess::startDetached(app, {}))
        qWarning() << "Could not launch" << app;
}
}

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setApplicationName("pers-keys");
    app.setApplicationDisplayName("Pers FastKeys");
    QDialog *sheet = cheatSheet();
    const auto args = app.arguments();
    if (args.contains("--self-test")) {
        const bool ok = sheet->findChildren<QLabel *>("key").size() == 8;
        std::cout << (ok ? "PERS_KEYS_PASS" : "PERS_KEYS_FAIL") << std::endl;
        delete sheet;
        return ok ? 0 : 1;
    }
    if (args.contains("--show")) {
        sheet->show();
        return app.exec();
    }
    app.setQuitOnLastWindowClosed(false);
    auto bind = [&](const char *id, const char *text, const char *key, auto function) {
        auto *action = new QAction(QString::fromUtf8(text), &app);
        action->setObjectName(QString::fromUtf8(id));
        QObject::connect(action, &QAction::triggered, &app, function);
        if (!KGlobalAccel::setGlobalShortcut(action, QKeySequence::fromString(QString::fromUtf8(key))))
            qWarning() << "Shortcut registration failed:" << key;
    };
    bind("cheatsheet", "Pers FastKeys cheatsheet", "Meta+K", [sheet] {
        sheet->showNormal();
        sheet->raise();
        sheet->activateWindow();
    });
    bind("terminal", "Open Terminal", "Meta+Return", [] { launch("/usr/local/bin/pers-terminal"); });
    bind("browser", "Open Firefox", "Meta+B", [] { launch("/usr/bin/firefox"); });
    return app.exec();
}
