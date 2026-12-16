#include "apple-emoji-font.h"
#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>
#include <QFileDialog>
#include <QFont>
#include <QFontDatabase>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMessageBox>
#include <QSize>
#include <QStringList>
#include <QPushButton>
#include <QSettings>
#include <QShortcut>
#include <QTextLayout>
#include <QVBoxLayout>
#include <QVector>

namespace {
bool verifiedFont(const QString &path)
{
    QFile file(path);
    QCryptographicHash hash(QCryptographicHash::Sha256);
    return file.size() == fontBytes && file.open(QIODevice::ReadOnly) &&
           hash.addData(&file) && hash.result().toHex() == fontDigest;
}
}

struct Emoji { QString group, glyph, name; };

int main(int argc, char **argv) {
    const bool testing = argc == 2 && QByteArray(argv[1]) == "--self-test";
    const auto desktop = qEnvironmentVariable("XDG_CURRENT_DESKTOP").toLower().split(':');
    if (!testing && desktop.contains("hyprland"))
        return 0;
    QApplication app(argc, argv);
    app.setOrganizationName("PersOS");
    app.setApplicationName("Emojys");

    QSettings settings;
    QStringList recent = settings.value("recent").toStringList();
    QVector<Emoji> emojis;
    QFile data(":/emojis.tsv");
    if (!data.open(QIODevice::ReadOnly)) return 1;
    for (const auto &line : QString::fromUtf8(data.readAll()).split('\n')) {
        const auto fields = line.split('\t');
        if (fields.size() == 3) emojis.push_back({fields[0], fields[1], fields[2]});
    }

    QWidget window;
    window.setObjectName("emojiWindow");
    window.setWindowTitle("Emojy's");
    window.setMinimumSize(580, 500);
    window.resize(820, 660);
    window.setStyleSheet(R"(
        QWidget#emojiWindow { background: #0D1711; color: #E8F4EB; }
        QLabel { background: transparent; }
        QLabel#eyebrow { color: #82E6A0; font-size: 10px; font-weight: 700; letter-spacing: 1px; }
        QLabel#title { color: #F3FBF5; font-size: 25px; font-weight: 700; }
        QLabel#subtitle { color: #9FB5A5; font-size: 13px; }
        QLabel#count { color: #9FB5A5; background: #14251A; border: 1px solid #294232;
                      border-radius: 12px; padding: 6px 11px; }
        QLineEdit, QComboBox {
            background: #14251A; color: #F1F8F2; border: 1px solid #2B4634;
            border-radius: 13px; padding: 11px 13px; selection-background-color: #3F8C57;
            font-size: 14px;
        }
        QLineEdit:focus, QComboBox:focus { border: 1px solid #83E69E; }
        QComboBox::drop-down { border: 0; width: 28px; }
        QComboBox QAbstractItemView {
            background: #14251A; color: #F1F8F2; selection-background-color: #28643D;
            border: 1px solid #2B4634; padding: 5px;
        }
        QListWidget {
            background: #101D15; border: 1px solid #213729; border-radius: 16px;
            padding: 9px; outline: 0;
        }
        QListWidget::item {
            background: #17271D; border: 1px solid #20392A; border-radius: 14px;
            margin: 3px; padding: 4px;
        }
        QListWidget::item:hover { background: #213A29; border-color: #497A55; }
        QListWidget::item:selected { background: #285D39; border: 1px solid #82E6A0; }
        QScrollBar:vertical { background: transparent; width: 10px; margin: 6px 1px; }
        QScrollBar::handle:vertical { background: #385440; border-radius: 5px; min-height: 28px; }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
        QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }
        QFrame#preview { background: #14251A; border: 1px solid #294232; border-radius: 16px; }
        QLabel#previewGlyph { font-size: 40px; }
        QLabel#previewName { color: #F3FBF5; font-size: 14px; font-weight: 600; }
        QLabel#status { color: #9FB5A5; font-size: 12px; }
        QPushButton#copy {
            color: #0A1A0F; background: #83E69E; border: 0; border-radius: 12px;
            padding: 11px 18px; font-size: 13px; font-weight: 700;
        }
        QPushButton#copy:hover { background: #A0F0B4; }
        QPushButton#copy:pressed { background: #65D887; }
        QPushButton#copy:disabled { background: #26382B; color: #718577; }
    )");

    auto *layout = new QVBoxLayout(&window);
    layout->setContentsMargins(22, 20, 22, 20);
    layout->setSpacing(13);

    auto *header = new QHBoxLayout;
    auto *heading = new QVBoxLayout;
    auto *eyebrow = new QLabel("PERS OS  ·  EMOJI PICKER");
    eyebrow->setObjectName("eyebrow");
    auto *title = new QLabel("Emojy's");
    title->setObjectName("title");
    auto *subtitle = new QLabel("Find an emoji. Copy it. Use it anywhere.");
    subtitle->setObjectName("subtitle");
    heading->addWidget(eyebrow);
    heading->addWidget(title);
    heading->addWidget(subtitle);
    header->addLayout(heading, 1);
    auto *count = new QLabel;
    count->setObjectName("count");
    count->setAlignment(Qt::AlignCenter);
    header->addWidget(count, 0, Qt::AlignTop);
    auto *chooseFont = new QPushButton("Import exact font…");
    header->addWidget(chooseFont, 0, Qt::AlignTop);
    layout->addLayout(header);

    auto *controls = new QHBoxLayout;
    controls->setSpacing(9);
    auto *search = new QLineEdit;
    search->setPlaceholderText("Search by name, feeling, or keyword…");
    search->setAccessibleName("Search emojis");
    search->setClearButtonEnabled(true);
    controls->addWidget(search, 1);
    auto *category = new QComboBox;
    category->setAccessibleName("Emoji category");
    category->addItems({"All", "Recent"});
    for (const auto &e : emojis)
        if (category->findText(e.group) < 0) category->addItem(e.group);
    category->setMinimumWidth(145);
    controls->addWidget(category);
    layout->addLayout(controls);

    auto *grid = new QListWidget;
    grid->setViewMode(QListView::IconMode);
    grid->setFlow(QListView::LeftToRight);
    grid->setWrapping(true);
    grid->setResizeMode(QListView::Adjust);
    grid->setMovement(QListView::Static);
    grid->setLayoutMode(QListView::Batched);
    grid->setBatchSize(200);
    grid->setGridSize(QSize(76, 72));
    grid->setSpacing(2);
    grid->setUniformItemSizes(true);
    grid->setAccessibleName("Emoji grid");

    const QString appleFamily = "Apple Color Emoji";
    const auto privateDir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    const auto pinnedPath = privateDir + "/AppleColorEmoji-Linux.ttf";
    auto registerFont = [&](const QString &path) {
        if (!verifiedFont(path)) return false;
        const int id = QFontDatabase::addApplicationFont(path);
        if (id < 0) return false;
        if (QFontDatabase::applicationFontFamilies(id).contains(appleFamily)) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 9, 0)
            QFontDatabase::setApplicationEmojiFontFamilies({appleFamily});
#endif
            return true;
        }
        QFontDatabase::removeApplicationFont(id);
        return false;
    };
    auto loadAppleFont = [&] {
        return !privateDir.isEmpty() && registerFont(pinnedPath);
    };
    // The ISO includes this read-only app asset for all users, without installing
    // it in Fontconfig's global font directories or writing to the home folder.
    const QString bundledPath = "/usr/share/pers/emojys/AppleColorEmoji-Linux.ttf";
    bool pinned = registerFont(bundledPath) || loadAppleFont();
    // Never use system or alternate emoji fonts in the picker.
    QFont emojiFont(appleFamily);
    emojiFont.setPixelSize(40);
    emojiFont.setStyleStrategy(QFont::NoFontMerging);
    if (pinned) {
        grid->setFont(emojiFont);
        subtitle->setText("Artwork: Apple Color Emoji");
    }
    layout->addWidget(grid, 1);

    auto *preview = new QFrame;
    preview->setObjectName("preview");
    auto *previewLayout = new QHBoxLayout(preview);
    previewLayout->setContentsMargins(14, 10, 14, 10);
    auto *previewGlyph = new QLabel;
    previewGlyph->setObjectName("previewGlyph");
    if (pinned) previewGlyph->setFont(emojiFont);
    previewGlyph->setFixedWidth(58);
    previewGlyph->setAlignment(Qt::AlignCenter);
    previewLayout->addWidget(previewGlyph);
    auto *previewText = new QVBoxLayout;
    auto *previewName = new QLabel("Choose an emoji");
    previewName->setObjectName("previewName");
    auto *status = new QLabel("Click an emoji or select it and press Copy.");
    status->setObjectName("status");
    previewText->addWidget(previewName);
    previewText->addWidget(status);
    previewLayout->addLayout(previewText, 1);
    auto *copy = new QPushButton("Copy emoji");
    copy->setObjectName("copy");
    copy->setEnabled(false);
    previewLayout->addWidget(copy);
    layout->addWidget(preview);

    auto refresh = [&] {
        grid->clear();
        if (!pinned) {
            count->setText("Font required");
            previewGlyph->clear();
            previewName->setText("Apple Color Emoji required");
            status->setText("Download or import the specified font to continue.");
            copy->setEnabled(false);
            search->setEnabled(false);
            category->setEnabled(false);
            return;
        }
        search->setEnabled(true);
        category->setEnabled(true);
        const QString query = search->text().trimmed();
        const QString group = category->currentText();
        for (const auto &e : emojis) {
            if (group == "Recent" && !recent.contains(e.glyph)) continue;
            if (group != "All" && group != "Recent" && group != e.group) continue;
            QString keywords = e.name;
            if (e.name == "loudly crying face")
                keywords += " sob sobbing crying tears face گریه";
            if (e.name.contains("heart")) keywords += " love قلب";
            if (e.name.contains("smil") || e.name.contains("laugh"))
                keywords += " happy خنده";
            if (!query.isEmpty() && !keywords.contains(query, Qt::CaseInsensitive) &&
                !e.glyph.contains(query)) continue;
            auto *item = new QListWidgetItem(e.glyph);
            // Put a pasted glyph before longer matches such as ❤️‍🔥 for ❤️.
            if (e.glyph == query) grid->insertItem(0, item);
            else grid->addItem(item);
            item->setTextAlignment(Qt::AlignCenter);
            item->setToolTip(e.name + " · " + e.group);
            item->setData(Qt::UserRole, e.name);
            item->setData(Qt::UserRole + 1, e.group);
        }
        count->setText(QString::number(grid->count()) + " emojis");
        copy->setEnabled(grid->count() > 0);
        if (grid->count()) grid->setCurrentRow(0);
        else {
            previewGlyph->clear();
            previewName->setText("No emoji found");
            status->setText("Try another search or category.");
        }
    };

    auto copySelected = [&] {
        auto *item = grid->currentItem();
        if (!item) return;
        const QString glyph = item->text();
        app.clipboard()->setText(glyph);
        recent.removeAll(glyph);
        recent.prepend(glyph);
        while (recent.size() > 60) recent.removeLast();
        settings.setValue("recent", recent);
        previewGlyph->setText(glyph);
        previewName->setText(item->data(Qt::UserRole).toString());
        status->setText("Copied to clipboard · paste with Ctrl+V");
    };

    QObject::connect(grid, &QListWidget::currentItemChanged, &window,
        [&](QListWidgetItem *item, QListWidgetItem *) {
            if (!item) return;
            previewGlyph->setText(item->text());
            previewName->setText(item->data(Qt::UserRole).toString());
            status->setText(item->data(Qt::UserRole + 1).toString());
        });
    QObject::connect(search, &QLineEdit::textChanged, &window,
        [&](const QString &) { refresh(); });
    QObject::connect(category, &QComboBox::currentTextChanged, &window,
        [&](const QString &) { refresh(); });
    QObject::connect(copy, &QPushButton::clicked, &window, copySelected);
    auto applyFont = [&] {
        pinned = true;
        grid->setFont(emojiFont);
        previewGlyph->setFont(emojiFont);
        subtitle->setText("Artwork: Apple Color Emoji");
        chooseFont->hide();
        refresh();
        grid->doItemsLayout();
        grid->viewport()->update();
    };

    // The pinned font stays in the picker's data directory, outside Fontconfig.
    QSaveFile output(pinnedPath);
    QCryptographicHash digest(QCryptographicHash::Sha256);
    QProcess transfer;
    auto *retry = new QPushButton("Retry download");
    header->addWidget(retry, 0, Qt::AlignTop);
    retry->hide();
    auto failed = [&] {
        if (output.isOpen()) {
            output.cancelWriting();
            output.commit(); // discard the cancelled temporary file
        }
        subtitle->setText("Download failed · retry or import the exact font");
        retry->show();
        chooseFont->show();
    };
    auto receive = [&] {
        const auto bytes = transfer.readAllStandardOutput();
        if (bytes.isEmpty()) return;
        if (output.pos() + bytes.size() > fontBytes || output.write(bytes) != bytes.size()) {
            output.cancelWriting();
            transfer.kill();
            return;
        }
        digest.addData(bytes);
        subtitle->setText(QString("Downloading Apple Emoji · %1%").arg(output.pos() * 100 / fontBytes));
    };
    QObject::connect(&transfer, &QProcess::readyReadStandardOutput, &window, receive);
    QObject::connect(&transfer, &QProcess::errorOccurred, &window, [&](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) failed();
    });
    QObject::connect(&transfer, &QProcess::finished, &window, [&](int code, QProcess::ExitStatus exit) {
        receive();
        if (exit != QProcess::NormalExit || code != 0 || output.pos() != fontBytes ||
            digest.result().toHex() != fontDigest || !output.commit() || !loadAppleFont()) {
            failed();
            return;
        }
        applyFont();
    });
    auto download = [&] {
        retry->hide();
        chooseFont->hide();
        if (privateDir.isEmpty() || !QDir().mkpath(privateDir) ||
            !output.open(QIODevice::WriteOnly)) {
            failed();
            return;
        }
        digest.reset();
        subtitle->setText("Downloading Apple Emoji…");
        transfer.start("/usr/bin/curl", {"--disable", "--fail", "--silent", "--location",
            "--proto", "=https", "--proto-redir", "=https", "--connect-timeout", "20",
            "--speed-limit", "1024", "--speed-time", "60", "--max-filesize",
            QString::number(fontBytes), fontUrl});
    };
    QObject::connect(&app, &QApplication::aboutToQuit, &window, [&] {
        transfer.disconnect(&window);
        if (transfer.state() != QProcess::NotRunning) {
            transfer.kill();
            transfer.waitForFinished(1000);
        }
    });
    QObject::connect(retry, &QPushButton::clicked, &window, download);
    QObject::connect(chooseFont, &QPushButton::clicked, &window, [&] {
        const auto path = QFileDialog::getOpenFileName(&window, "Import AppleColorEmoji-Linux.ttf", {},
                                                       "TrueType fonts (*.ttf)");
        if (path.isEmpty()) return;
        if (!verifiedFont(path)) {
            QMessageBox::warning(&window, "Incorrect font",
                                 "Only the specified AppleColorEmoji-Linux.ttf release is accepted.");
            return;
        }
        // Copy atomically so the picker stays usable if the original file moves.
        QFile source(path);
        QSaveFile target(pinnedPath);
        bool ok = !privateDir.isEmpty() && QDir().mkpath(privateDir) &&
                  source.open(QIODevice::ReadOnly) && target.open(QIODevice::WriteOnly);
        while (ok && !source.atEnd()) {
            const auto bytes = source.read(1024 * 1024);
            ok = !bytes.isEmpty() && target.write(bytes) == bytes.size();
        }
        if (!ok || !target.commit() || !loadAppleFont()) {
            QMessageBox::warning(&window, "Font unavailable", "Could not save the verified font.");
            return;
        }
        retry->hide();
        applyFont();
    });
    chooseFont->setVisible(!pinned);
    if (!testing && !pinned)
        download();
    QObject::connect(grid, &QListWidget::itemClicked, &window,
        [&](QListWidgetItem *) { copySelected(); });
    QObject::connect(grid, &QListWidget::itemActivated, &window,
        [&](QListWidgetItem *) { copySelected(); });

    auto *copyKey = new QShortcut(QKeySequence("Ctrl+C"), grid);
    QObject::connect(copyKey, &QShortcut::activated, &window, copySelected);
    auto *focusKey = new QShortcut(QKeySequence("Ctrl+F"), &window);
    QObject::connect(focusKey, &QShortcut::activated, search, [search] { search->setFocus(); });

    refresh();
    if (testing) {
        if (emojis.size() != 3781) return 1;
        if (!pinned) {
            // The offline ISO smoke test must never download or use a substitute.
            if (grid->count() != 0 || !previewGlyph->text().isEmpty() ||
                copy->isEnabled() || search->isEnabled()) return 1;
            qInfo("Catalog and missing-font state checked; Apple rendering requires the verified font.");
            return 0;
        }
        if (grid->count() != 3781 || grid->grab().isNull()) return 1;
        QFont testFont = grid->font();
        for (const auto &e : emojis) {
            QTextLayout text(e.glyph, testFont);
            text.beginLayout();
            text.createLine();
            text.endLayout();
            const auto runs = text.glyphRuns();
            // Apple layers some multi-person sequences at a single position.
            const auto ids = runs.isEmpty() ? QList<quint32>{} : runs.first().glyphIndexes();
            const auto positions = runs.isEmpty() ? QList<QPointF>{} : runs.first().positions();
            if (runs.size() != 1 || runs.first().rawFont().familyName() != appleFamily ||
                ids.isEmpty() || ids.contains(0u) ||
                positions.size() != ids.size() || positions.count(positions.first()) != ids.size()) {
                qCritical("Failed to render %s", qPrintable(e.name));
                return 1;
            }
        }
        search->setText("sob");
        if (previewGlyph->text() != "😭") return 1;
        search->setText("❤️");
        if (previewGlyph->text() != "❤️") return 1;
        qInfo("Checked %d emoji and exact search", int(emojis.size()));
        return 0;
    }
    search->setFocus();
    window.show();
    return app.exec();
}
