#include "apple-emoji-font.h"
#include <QApplication>
#include <QComboBox>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QLabel>
#include <QMessageBox>
#include <QProcess>
#include <QPushButton>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QVBoxLayout>
#include <QXmlStreamWriter>

namespace {
QStringList listFonts(const QString &pattern)
{
    QProcess fc;
    fc.start("/usr/bin/fc-list", {pattern, "-f", "%{family[0]}\n"});
    if (!fc.waitForFinished(5000) || fc.exitCode() != 0) return {};
    auto result = QString::fromUtf8(fc.readAllStandardOutput()).split('\n', Qt::SkipEmptyParts);
    result.removeDuplicates();
    result.sort(Qt::CaseInsensitive);
    return result;
}

QString verifiedApple()
{
    const auto data = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    for (const auto &path : {QString("/usr/share/pers/emojys/AppleColorEmoji-Linux.ttf"),
                            data + "/PersOS/Emojys/AppleColorEmoji-Linux.ttf"}) {
        QFile f(path);
        QCryptographicHash hash(QCryptographicHash::Sha256);
        if (f.size() == fontBytes && f.open(QIODevice::ReadOnly) &&
            hash.addData(&f) && hash.result().toHex() == fontDigest)
            return path;
    }
    return {};
}

void rule(QXmlStreamWriter &xml, const QString &family, const QString &choice, bool persian)
{
    xml.writeStartElement("match");
    xml.writeAttribute("target", "pattern");
    if (persian) {
        xml.writeStartElement("test");
        xml.writeAttribute("name", "lang");
        xml.writeAttribute("compare", "contains");
        xml.writeTextElement("string", "fa");
        xml.writeEndElement();
    }
    xml.writeStartElement("test");
    xml.writeAttribute("name", "family");
    xml.writeAttribute("compare", "eq");
    xml.writeTextElement("string", family);
    xml.writeEndElement();
    xml.writeStartElement("edit");
    xml.writeAttribute("name", "family");
    // For emoji families insert at their position, leaving ordinary text ahead.
    xml.writeAttribute("mode", persian ? "prepend_first" : "prepend");
    xml.writeAttribute("binding", "strong");
    xml.writeTextElement("string", choice);
    xml.writeEndElement();
    xml.writeEndElement();
}

bool saveFonts(const QString &path, const QString &persian, const QString &emoji,
               const QString &apple)
{
    if (!QDir().mkpath(QFileInfo(path).absolutePath())) return false;
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) return false;
    QXmlStreamWriter xml(&file);
    xml.setAutoFormatting(true);
    xml.writeStartDocument();
    xml.writeDTD("<!DOCTYPE fontconfig SYSTEM \"urn:fontconfig:fonts.dtd\">");
    xml.writeStartElement("fontconfig");
    if (emoji == "Apple Color Emoji" && !apple.isEmpty())
        xml.writeTextElement("dir", QFileInfo(apple).absolutePath());
    if (!persian.isEmpty()) {
        rule(xml, "Vazirmatn", persian, true);
        rule(xml, "sans-serif", persian, true);
        rule(xml, "Noto Sans", persian, true);
    }
    if (!emoji.isEmpty()) {
        for (auto name : {"Apple Color Emoji", "Pers Color Emoji", "Noto Color Emoji", "emoji"})
            rule(xml, name, emoji, false);
    }
    xml.writeEndDocument();
    return !xml.hasError() && file.commit();
}

QLabel *description(const QString &text)
{
    auto label = new QLabel(text);
    label->setWordWrap(true);
    return label;
}
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    app.setDesktopFileName("pers-fonts");
    app.setApplicationDisplayName("Fonts");
    QSettings settings("Pers", "FontPreferences");
    const bool testing = app.arguments().contains("--self-test");
    if (testing) {
        QTemporaryDir tmp;
        const auto path = tmp.filePath("fonts.conf");
        if (!saveFonts(path, "Test & Font", "Apple Color Emoji", "/tmp/font.ttf")) return 1;
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) return 1;
        auto contents = file.readAll();
        return contents.contains("Test &amp; Font") && contents.contains("Apple Color Emoji") &&
            contents.contains("prepend_first") && contents.contains("<dir>/tmp</dir>") ? 0 : 1;
    }
    const auto config = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    const auto path = config + "/pers/font-preferences.conf";
    const auto apple = verifiedApple();
    if (!apple.isEmpty()) QFontDatabase::addApplicationFont(apple);

    QWidget window;
    window.setWindowTitle("Fonts");
    window.resize(540, 410);
    auto layout = new QVBoxLayout(&window);
    layout->setContentsMargins(22, 20, 22, 20);
    layout->setSpacing(12);
    auto heading = new QLabel("Fonts");
    auto font = heading->font();
    font.setBold(true);
    font.setPointSize(19);
    heading->setFont(font);
    layout->addWidget(heading);
    layout->addWidget(description("Choose fonts for Persian and emoji text. Normal interface fonts stay unchanged."));
    layout->addWidget(new QLabel("Persian text"));
    auto persian = new QComboBox;
    persian->addItem("Default (Vazirmatn)", "");
    for (const auto &family : listFonts(":lang=fa"))
        persian->addItem(family, family);
    persian->setCurrentIndex(qMax(0, persian->findData(settings.value("persian"))));
    layout->addWidget(persian);
    auto sample = new QLabel(QString::fromUtf8("سلام، به پرس لینوکس خوش آمدید!"));
    sample->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    layout->addWidget(sample);

    layout->addWidget(new QLabel("Emoji text"));
    auto emoji = new QComboBox;
    emoji->addItem("Default (Apple when available)", "");
    if (!apple.isEmpty()) emoji->addItem("Apple Color Emoji", "Apple Color Emoji");
    // These affect system applications only. Emojy's always uses the pinned Apple font.
    for (const auto &family : listFonts(":color=true"))
        if (family != "Apple Color Emoji") emoji->addItem(family, family);
    emoji->setCurrentIndex(qMax(0, emoji->findData(settings.value("emoji"))));
    layout->addWidget(emoji);
    auto emojiSample = new QLabel;
    layout->addWidget(emojiSample);
    auto updatePreview = [&] {
        QFont pf(persian->currentData().toString().isEmpty() ? "Vazirmatn" : persian->currentData().toString());
        pf.setPixelSize(22);
        sample->setFont(pf);
        auto selected = emoji->currentData().toString();
        if (selected.isEmpty() && !apple.isEmpty()) selected = "Apple Color Emoji";
        QFont ef(selected.isEmpty() ? QApplication::font().family() : selected);
        ef.setPixelSize(30);
        emojiSample->setFont(ef);
        emojiSample->setText(QString::fromUtf8("😀 😭 ❤️ 🐱 🌈"));
    };
    QObject::connect(persian, &QComboBox::currentIndexChanged, updatePreview);
    QObject::connect(emoji, &QComboBox::currentIndexChanged, updatePreview);
    updatePreview();
    if (apple.isEmpty()) layout->addWidget(description("Apple emoji font unavailable. Open Emojy's to obtain the exact font, then reopen Fonts."));
    layout->addWidget(description("Changes apply to applications using system font matching. Reopen apps to see the new fonts. Emojy's always uses Apple."));
    auto apply = new QPushButton("Apply");
    layout->addWidget(apply);
    auto result = new QLabel;
    layout->addWidget(result);
    QObject::connect(apply, &QPushButton::clicked, [&] {
        const auto p = persian->currentData().toString();
        const auto e = emoji->currentData().toString();
        const auto fontChoice = e.isEmpty() && !apple.isEmpty() ? QString("Apple Color Emoji") : e;
        if (config.isEmpty() || !saveFonts(path, p, fontChoice, apple)) {
            QMessageBox::warning(&window, "Fonts", "Could not save your font preferences.");
            return;
        }
        settings.setValue("persian", p);
        settings.setValue("emoji", e);
        result->setText("Saved. Reopen applications to apply.");
    });
    window.show();
    return app.exec();
}
