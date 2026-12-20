#pragma once

#include <QHash>
#include <QIcon>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QResizeEvent>
#include <QGridLayout>

namespace StoreArt {

// Keep the tab bar and search field legible even without a desktop icon theme.
enum class Symbol { Discover, Search, Installed, Updates, Refresh, Bag };
inline QPixmap glyph(Symbol symbol, QColor color, int size, qreal ratio)
{
    QPixmap img(qRound(size * ratio), qRound(size * ratio));
    img.setDevicePixelRatio(ratio);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(size / 24., size / 24.);
    p.setPen(QPen(color, 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    switch (symbol) {
    case Symbol::Discover:
        for (int x : {3, 14})
            for (int y : {3, 14})
                p.drawRoundedRect(QRectF(x, y, 7, 7), 2, 2);
        break;
    case Symbol::Search:
        p.drawEllipse(QRectF(3, 3, 14, 14));
        p.drawLine(15, 15, 21, 21);
        break;
    case Symbol::Installed:
        p.drawRoundedRect(QRectF(3, 4, 18, 16), 4, 4);
        p.drawPolyline(QPolygonF{{7.5, 12}, {11, 15.5}, {16.5, 9}});
        break;
    case Symbol::Updates:
        p.drawLine(12, 16, 12, 3);
        p.drawPolyline(QPolygonF{{6, 9}, {12, 3}, {18, 9}});
        p.drawPolyline(QPolygonF{{3, 16}, {3, 20}, {21, 20}, {21, 16}});
        break;
    case Symbol::Refresh:
        p.drawArc(QRectF(4, 4, 16, 16), 42 * 16, 285 * 16);
        p.drawPolyline(QPolygonF{{19, 3}, {19, 8}, {14, 8}});
        break;
    case Symbol::Bag: {
        QLinearGradient g(0, 0, 22, 24);
        g.setColorAt(0, QColor("#22c6fc"));
        g.setColorAt(1, QColor("#3053ef"));
        p.setPen(Qt::NoPen);
        p.setBrush(g);
        p.drawRoundedRect(QRectF(0, 0, 24, 24), 6, 6);
        p.setBrush(Qt::white);
        p.drawRoundedRect(QRectF(5, 8, 14, 11.5), 2.6, 2.6);
        p.setPen(QPen(Qt::white, 1.5));
        p.setBrush(Qt::NoBrush);
        p.drawArc(QRectF(9, 4, 6, 8), 0, 180 * 16);
        p.setPen(QPen(color, 1.4, Qt::SolidLine, Qt::RoundCap));
        p.drawArc(QRectF(9, 10, 6, 6), 200 * 16, 140 * 16);
        break;
    }
    }
    return img;
}

// Small illustrations drawn in a 100 × 100 coordinate space.
enum class Art { Papers, Terminal, Swatches, Music, Gamepad, Mixer };
inline void illustration(QPainter &p, Art art)
{
    p.setPen(Qt::NoPen);
    const QColor shadow(18, 14, 85, 55);
    auto box = [&](QRectF r, qreal radius, QColor color) {
        p.setBrush(color);
        p.drawRoundedRect(r, radius, radius);
    };
    auto stroke = [&](QColor color, qreal width) {
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(color, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    };
    p.translate(50, 50);
    p.rotate(art == Art::Swatches ? 12 : -12);
    p.translate(-50, -50);
    switch (art) {
    case Art::Papers:
        box({22, 25, 55, 66}, 7, shadow);
        box({19, 19, 56, 67}, 7, "#95e7ff");
        box({27, 12, 56, 67}, 7, "#ffffff");
        box({36, 22, 27, 7}, 3, "#52a0fb");
        for (int y : {41, 52, 63}) box({36., double(y), y == 63 ? 23. : 36., 4}, 2, "#acd6fe");
        break;
    case Art::Terminal:
        box({10, 26, 82, 62}, 10, shadow);
        box({9, 20, 82, 62}, 10, "#242451");
        for (int i = 0; i < 3; ++i) {
            p.setBrush(QColor(i == 0 ? "#ff7577" : i == 1 ? "#ffcf57" : "#62ebbb"));
            p.drawEllipse(17 + 10 * i, 28, 6, 6);
        }
        stroke("#91fff3", 5);
        p.drawPolyline(QPolygonF{{25, 46}, {35, 55}, {25, 64}});
        p.drawLine(45, 64, 62, 64);
        break;
    case Art::Swatches:
        for (int i = 0; i < 3; ++i) {
            p.save();
            p.translate(30, 75);
            p.rotate(74 - i * 36);
            box({-12, -62, 26, 77}, 6, shadow);
            box({-13, -65, 26, 77}, 6, Qt::white);
            QColor hue = i == 0 ? QColor("#6857fa") : i == 1 ? QColor("#21c4cc") : QColor("#ff5864");
            for (int j = 0; j < 3; ++j)
                box({-10, double(-62 + j * 17), 20, 16}, 2, hue.lighter(100 + j * 23));
            p.restore();
        }
        p.setBrush(QColor("#482f66"));
        p.drawEllipse(26, 71, 8, 8);
        break;
    case Art::Music:
        for (int offset : {5, 0}) {
            p.save();
            p.translate(0, offset);
            auto color = offset ? shadow : QColor(Qt::white);
            box({32, 18, 45, 14}, 4, color);
            for (int x : {32, 70}) {
                box({double(x), 21, 7, 49}, 3, color);
                p.drawEllipse(x - 18, 58, 25, 21);
            }
            p.restore();
        }
        break;
    case Art::Gamepad: {
        QPainterPath body;
        body.moveTo(32, 25);
        body.cubicTo(16, 25, 11, 43, 7, 67);
        body.cubicTo(4, 86, 20, 88, 34, 66);
        body.lineTo(66, 66);
        body.cubicTo(80, 88, 96, 86, 93, 67);
        body.cubicTo(89, 43, 84, 25, 68, 25);
        body.closeSubpath();
        p.fillPath(body.translated(0, 6), shadow);
        p.fillPath(body.translated(0, 3), QColor("#d7daff"));
        p.fillPath(body, Qt::white);
        box({20, 43, 21, 6}, 2, "#433c6f");
        box({27.5, 35.5, 6, 21}, 2, "#433c6f");
        p.setBrush(QColor("#ff6660"));
        p.drawEllipse(61, 46, 9, 9);
        p.setBrush(QColor("#6556f0"));
        p.drawEllipse(71, 36, 9, 9);
        break;
    }
    case Art::Mixer:
        for (int i = 0; i < 3; ++i) {
            int y = 26 + 24 * i, x = i == 1 ? 66 : 34 + i * 5;
            box({16., y - 3., 68, 6}, 3, "#94e8ff");
            p.setBrush(shadow);
            p.drawEllipse(x - 10, y - 7, 20, 20);
            p.setBrush(Qt::white);
            p.drawEllipse(x - 10, y - 10, 20, 20);
        }
        break;
    }
}

// Offline artwork for suggested applications whose own icons are not installed yet.
inline QPixmap appIcon(const QString &name, qreal ratio)
{
    static const QHash<QString, QPair<QColor, QColor>> colors = {
        {"firefox", {"#ffaf39", "#ed376b"}}, {"libreoffice-fresh", {"#52d699", "#079166"}},
        {"gimp", {"#8f85ff", "#5842b8"}}, {"vlc", {"#ffbe54", "#fa631c"}},
        {"krita", {"#ff9bb4", "#ce3c8c"}}, {"qtcreator", {"#51d4dd", "#148baf"}},
        {"supertuxkart", {"#89b6ff", "#4b55e3"}}
    };
    if (!colors.contains(name)) return {};
    QPixmap img(qRound(54 * ratio), qRound(54 * ratio));
    img.setDevicePixelRatio(ratio);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    QLinearGradient g(0, 0, 16, 54);
    const auto shades = colors.value(name);
    g.setColorAt(0, shades.first);
    g.setColorAt(1, shades.second);
    p.setBrush(g);
    p.drawRoundedRect(QRectF(0, 0, 54, 54), 14, 14);
    p.setBrush(Qt::white);
    if (name == "firefox") {
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(Qt::white, 2.2));
        p.translate(27, 27);
        p.rotate(-24);
        p.drawEllipse(QPointF(), 16, 16);
        p.drawEllipse(QPointF(), 7, 16);
        p.drawLine(-16, 0, 16, 0);
    } else if (name == "gimp") {
        p.drawEllipse(29, 11, 10, 10);
        p.drawPolygon(QPolygonF{{7, 38}, {20, 19}, {30, 32}, {36, 25}, {47, 38}});
    } else if (name == "vlc") {
        p.drawPolygon(QPolygonF{{19, 12}, {43, 27}, {19, 42}});
    } else {
        p.translate(3, 3);
        p.scale(.48, .48);
        illustration(p, name == "libreoffice-fresh" ? Art::Papers : name == "krita" ? Art::Swatches :
                        name == "qtcreator" ? Art::Terminal : Art::Gamepad);
    }
    return img;
}

class Tile final : public QPushButton {
    Art art;
    QColor start, end;
public:
    Tile(QString title, Art art, QColor start, QColor end)
        : QPushButton(title), art(art), start(start), end(end)
    {
        setCursor(Qt::PointingHandCursor);
        setObjectName("collection");
        setFixedHeight(106);
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        QRectF bounds = rect();
        QLinearGradient g(bounds.bottomLeft(), bounds.topRight());
        g.setColorAt(0, start);
        g.setColorAt(1, end);
        QPainterPath clip;
        clip.addRoundedRect(bounds, 17, 17);
        p.setClipPath(clip);
        p.fillPath(clip, g);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 255, 255, 28));
        p.drawEllipse(QPointF(width() - 34, 14), 79, 79);
        p.drawEllipse(QPointF(width() - 21, 10), 57, 57);
        p.save();
        int side = qBound(61, width() / 3, 92);
        p.translate(width() - side - 9, 3);
        p.scale(side / 100., side / 100.);
        illustration(p, art);
        p.restore();
        if (underMouse() || isDown())
            p.fillRect(rect(), isDown() ? QColor(0, 0, 0, 34) : QColor(255, 255, 255, 18));
        QFont f = font();
        f.setWeight(QFont::Bold);
        f.setPixelSize(width() < 210 ? 16 : 19);
        p.setFont(f);
        p.setPen(Qt::white);
        p.drawText(rect().adjusted(14, 0, -6, -12), Qt::AlignBottom | Qt::AlignLeft, text());
        if (hasFocus()) {
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(Qt::white, 2));
            p.drawRoundedRect(bounds.adjusted(4, 4, -4, -4), 13, 13);
        }
    }
};

class Grid final : public QWidget {
    QGridLayout *grid = new QGridLayout(this);
    QList<Tile *> tiles;
    int columns = 0;
public:
    Grid()
    {
        grid->setContentsMargins(0, 0, 0, 0);
        grid->setSpacing(12);
    }
    void add(Tile *tile)
    {
        tiles << tile;
        grid->addWidget(tile, (tiles.size() - 1) / 3, (tiles.size() - 1) % 3);
    }
    void resizeEvent(QResizeEvent *event) override
    {
        const int count = event->size().width() < 660 ? 2 : 3;
        if (columns == count) return;
        columns = count;
        for (int i = 0; i < tiles.size(); ++i) {
            grid->removeWidget(tiles[i]);
            grid->addWidget(tiles[i], i / columns, i % columns);
        }
        updateGeometry();
    }
};
} // namespace StoreArt
