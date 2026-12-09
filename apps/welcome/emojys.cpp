#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QFile>
#include <QFont>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSettings>
#include <QShortcut>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QVector>

struct Emoji { QString group, glyph, name; };

int main(int argc, char **argv) {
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
    window.setWindowTitle("Emojy's");
    window.resize(650, 540);
    window.setStyleSheet(
        "QWidget{background:#10241a;color:#ecf5ef;}"
        "QLineEdit,QComboBox{background:#1b3527;border:1px solid #47644f;border-radius:8px;padding:10px;}"
        "QListWidget{background:#142c20;border:0;border-radius:10px;}"
        "QListWidget::item{border-radius:8px;}"
        "QListWidget::item:selected{background:#39744c;}"
        "QPushButton{background:#86d99a;color:#10241a;border:0;border-radius:8px;padding:10px;}");
    auto *layout = new QVBoxLayout(&window);
    layout->setContentsMargins(20,20,20,20);
    auto *title = new QLabel("Emojy's");
    QFont heading = title->font(); heading.setPointSize(22); heading.setBold(true);
    title->setFont(heading);
    layout->addWidget(title);
    layout->addWidget(new QLabel("Choose an emoji, then paste it anywhere with Ctrl+V."));
    auto *search = new QLineEdit;
    search->setPlaceholderText("Search: sob, heart, cat, flag...");
    search->setAccessibleName("Search emojis");
    layout->addWidget(search);
    auto *category = new QComboBox;
    category->setAccessibleName("Emoji category");
    category->addItems({"All", "Recent"});
    for (const auto &e : emojis)
        if (category->findText(e.group) < 0) category->addItem(e.group);
    layout->addWidget(category);
    auto *grid = new QListWidget;
    grid->setViewMode(QListView::IconMode);
    grid->setResizeMode(QListView::Adjust);
    grid->setMovement(QListView::Static);
    grid->setGridSize(QSize(62,58));
    grid->setSpacing(3);
    grid->setUniformItemSizes(true);
    QFont emojiFont;
    emojiFont.setFamilies({"Apple Color Emoji", "Noto Color Emoji"});
    emojiFont.setPointSize(26);
    grid->setFont(emojiFont);
    grid->setAccessibleName("Emoji grid");
    layout->addWidget(grid, 1);
    auto *bottom = new QHBoxLayout;
    auto *status = new QLabel;
    status->setWordWrap(true);
    auto *copy = new QPushButton("Copy");
    bottom->addWidget(status,1); bottom->addWidget(copy);
    layout->addLayout(bottom);
    auto refresh = [&] {
        grid->clear();
        const QString query = search->text().trimmed();
        const QString group = category->currentText();
        for (const auto &e : emojis) {
            if (group == "Recent" && !recent.contains(e.glyph)) continue;
            if (group != "All" && group != "Recent" && group != e.group) continue;
            QString keywords = e.name;
            if (e.name == "loudly crying face") keywords += " sob sobbing crying tears گریه";
            if (e.name.contains("heart")) keywords += " love قلب";
            if (e.name.contains("smil") || e.name.contains("laugh")) keywords += " happy خنده";
            if (!query.isEmpty() && !keywords.contains(query, Qt::CaseInsensitive) && !e.glyph.contains(query)) continue;
            auto *item = new QListWidgetItem(e.glyph, grid);
            item->setTextAlignment(Qt::AlignCenter);
            item->setToolTip(e.name);
            item->setData(Qt::UserRole, e.name);
        }
        status->setText(QString::number(grid->count()) + " emojis");
        if (grid->count()) grid->setCurrentRow(0);
    };
    auto copySelected = [&] {
        auto *item = grid->currentItem();
        if (!item) return;
        const QString glyph = item->text();
        app.clipboard()->setText(glyph);
        recent.removeAll(glyph); recent.prepend(glyph);
        while (recent.size() > 60) recent.removeLast();
        settings.setValue("recent", recent);
        status->setText("Copied: " + item->data(Qt::UserRole).toString() + " — paste with Ctrl+V");
    };
    QObject::connect(search, &QLineEdit::textChanged, &window, [&](const QString &) { refresh(); });
    QObject::connect(category, &QComboBox::currentTextChanged, &window, [&](const QString &) { refresh(); });
    QObject::connect(copy, &QPushButton::clicked, &window, copySelected);
    QObject::connect(grid, &QListWidget::itemClicked, &window, [&](QListWidgetItem *) { copySelected(); });
    QObject::connect(grid, &QListWidget::itemActivated, &window, [&](QListWidgetItem *) { copySelected(); });
    auto *copyKey = new QShortcut(QKeySequence("Ctrl+C"), grid);
    QObject::connect(copyKey, &QShortcut::activated, &window, copySelected);
    auto *focusKey = new QShortcut(QKeySequence("Ctrl+F"), &window);
    QObject::connect(focusKey, &QShortcut::activated, search, [=] { search->setFocus(); });
    refresh();
    search->setFocus();
    window.show();
    return app.exec();
}
