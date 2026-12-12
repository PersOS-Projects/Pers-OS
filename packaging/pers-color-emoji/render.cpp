// Build-time glyph renderer. All coordinates use the 136 x 128 CBDT strike.
#include <QCoreApplication>
#include <QImage>
#include <QPainter>
#include <QPainterPath>
#include <QTextStream>
#include <algorithm>
#include <cmath>
#include <string_view>

namespace {
const QColor ink("#532813");
const QColor brown("#6f3510");
const QColor gleam(255, 251, 193, 142);

void curve(QPainter &p, QPointF a, QPointF b, QPointF c, qreal width = 5,
           QColor color = ink) {
    QPainterPath path(a);
    path.quadTo(b, c);
    p.strokePath(path, QPen(color, width, Qt::SolidLine, Qt::RoundCap));
}

void oval(QPainter &p, qreal x, qreal y, qreal rx, qreal ry, const QBrush &fill) {
    p.setBrush(fill);
    p.drawEllipse(QPointF(x, y), rx, ry);
}

void heart(QPainter &p, qreal x, qreal y, qreal scale, qreal angle) {
    p.save();
    p.translate(x, y);
    p.rotate(angle);
    p.scale(scale, scale);
    QPainterPath path({0, 17});
    path.cubicTo(-38, -7, -11, -26, 0, -11);
    path.cubicTo(11, -26, 38, -7, 0, 17);
    QRadialGradient red(-6, -8, 24);
    red.setColorAt(0, QColor("#ff8395"));
    red.setColorAt(.38, QColor("#ff2847"));
    red.setColorAt(1, QColor("#b40024"));
    p.fillPath(path, red);
    curve(p, {-13, -5}, {-12, -11}, {-7, -11}, 2, QColor("#ffbcc6"));
    p.restore();
}

void drop(QPainter &p, qreal x, qreal y, qreal angle) {
    p.save();
    p.translate(x, y);
    p.rotate(angle);
    QPainterPath path({0, -18});
    path.cubicTo(-3, -11, -13, -1, -12, 6);
    path.cubicTo(-10, 21, 10, 21, 12, 6);
    path.cubicTo(13, -1, 3, -11, 0, -18);
    QRadialGradient water(4, 8, 22);
    water.setColorAt(0, QColor("#9ff9ff"));
    water.setColorAt(.54, QColor("#34b7fc"));
    water.setColorAt(1, QColor("#0473d9"));
    p.fillPath(path, water);
    p.strokePath(path, QPen(QColor("#117cd3"), 1));
    curve(p, {-7, 6}, {-9, 3}, {-4, -4}, 2.4, Qt::white);
    p.restore();
}

void grin(QPainter &p, bool closed, bool wide) {
    const int top = wide ? 63 : 70;
    const int bottom = wide ? 111 : 105;
    QPainterPath mouth({32, qreal(top)});
    mouth.cubicTo(45, top + 5, 91, top + 5, 104, top);
    mouth.cubicTo(102, bottom + 12, 34, bottom + 12, 32, top);
    QLinearGradient inside(0, top, 0, bottom);
    inside.setColorAt(0, QColor("#30120d"));
    inside.setColorAt(1, QColor("#9c3641"));
    p.fillPath(mouth, inside);
    p.save();
    p.setClipPath(mouth);
    if (!closed) oval(p, 68, bottom + 6, 28, 17, QColor("#f4727c"));
    QLinearGradient teeth(0, top, 0, top + 14);
    teeth.setColorAt(0, QColor("#b89677"));
    teeth.setColorAt(.7, Qt::white);
    oval(p, 68, top - 4, 40, closed ? 57 : 20, teeth);
    p.restore();
    p.strokePath(mouth, QPen(brown, 2.3));
}

// These expressions share one lit sphere, with separate features for each face.
QImage face(char32_t cp) {
    auto is = [cp](std::u32string_view group) { return group.find(cp) != group.npos; };
    if (!is(U"😀😃😄😁😆😅🤣😂🙂🙃😉😊😇🥰😍🤩😘😗☺😚😙🥲😋😛😜🤪😝🤐🤨😐😑😶😏😒🙄😬😌😔😴😵😎😕🫤😟🙁☹😮😯😲😳🥺🥹😦😧😢😭😖😣😞😓😩😫😡😠"))
        return {};
    QImage img(136 * 3, 128 * 3, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.scale(3, 3);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.translate(68, 64);
    if (cp == U'🙃') p.rotate(180);
    if (cp == U'🤪') p.rotate(-12);
    if (cp == U'🤣') { p.scale(.9, .9); p.rotate(-30); }
    if (cp == U'😇') { p.translate(0, 6); p.scale(.89, .89); }
    p.translate(-68, -64);
    const bool red = cp == U'😡';
    QRadialGradient light(68, 64, 60, 65, 34);
    light.setColorAt(0, QColor(red ? "#ffac5c" : "#fffba0"));
    light.setColorAt(.53, QColor(red ? "#ff6d38" : "#ffda39"));
    light.setColorAt(.83, QColor(red ? "#f84424" : "#ffb20e"));
    light.setColorAt(.97, QColor(red ? "#d4270d" : "#f68b00"));
    light.setColorAt(1, QColor(red ? "#ad2008" : "#e37d00"));
    oval(p, 68, 64, 60, 60, light);
    QRadialGradient shine(0, 0, 1);
    shine.setColorAt(0, QColor(255, 255, 255, 202));
    shine.setColorAt(1, QColor(255, 255, 255, 0));
    p.save();
    p.translate(67, 18);
    p.scale(39, 12);
    oval(p, 0, 0, 1, 1, shine);
    p.restore();

    for (int side : {-1, 1}) {
        p.save();
        p.translate(68 + side * 24, 53);
        p.scale(-side, 1); // Positive x points towards the nose on both sides.
        if (is(U"😊🥰☺😚😋😳🥹🥺")) {
            QRadialGradient blush(-9, 16, 23);
            blush.setColorAt(0, QColor(255, 85, 49, 194));
            blush.setColorAt(1, QColor(255, 79, 45, 0));
            oval(p, -9, 16, 23, 23, blush);
        }
        if (cp == U'😭') {
            QLinearGradient stream(-9, 0, 9, 0);
            stream.setColorAt(0, QColor("#0873cf"));
            stream.setColorAt(.23, QColor("#85e5ff"));
            stream.setColorAt(.82, QColor("#35affd"));
            stream.setColorAt(1, QColor("#0463c4"));
            p.setBrush(stream);
            p.drawRoundedRect(QRectF(-9, 0, 18, 72), 5, 5);
            curve(p, {-5, 6}, {-6, 43}, {-5, 66}, 1.6, QColor("#d2f8ff"));
        }
        if (is(U"😟😯😲😳🥺🥹😧😢😭😩😫😣") || (cp == U'🤨' && side == 1)) {
            curve(p, {-17, -9}, {-6, -20}, {5, -20}, 4.3, brown);
        } else if (is(U"😠😡🤨")) {
            curve(p, {-15, -12}, {-4, -3}, {11, -3}, 5.3);
        }
        if (cp == U'😍') {
            heart(p, 0, 0, 1.09, -12);
        } else if (cp == U'🤩') {
            QPolygonF star;
            for (int i = 0; i < 10; ++i) {
                const double a = i * .628319 - .16;
                const int r = i % 2 ? 10 : 22;
                star << QPointF(r * std::sin(a), -r * std::cos(a));
            }
            QLinearGradient ruby(0, -21, 0, 21);
            ruby.setColorAt(0, QColor("#ff7060"));
            ruby.setColorAt(1, QColor("#ce0024"));
            p.setBrush(ruby);
            p.drawPolygon(star);
        } else if (cp == U'😎') {
            QLinearGradient glass(0, -15, 0, 15);
            glass.setColorAt(0, QColor("#182136"));
            glass.setColorAt(.4, QColor("#384769"));
            glass.setColorAt(1, QColor("#0a0a15"));
            curve(p, {-33, -10}, {0, -15}, {25, -9}, 6, QColor("#14131c"));
            p.setBrush(glass);
            p.setPen(QPen(QColor("#161620"), 3));
            p.drawRoundedRect(QRectF(-23, -14, 42, 32), 11, 12);
            curve(p, {-16, 0}, {-16, -9}, {-6, -9}, 3, QColor("#8395b8"));
        } else if (cp == U'🙄') {
            oval(p, 0, 0, 18, 19, Qt::white);
            oval(p, 0, -10, 7, 8, ink);
        } else if (is(U"😆🤣😝😖😣😫")) {
            curve(p, {-11, -9}, {0, 0}, {10, 2}, 5.8);
            curve(p, {-12, 9}, {0, 1}, {10, 2}, 5.8);
        } else if (cp == U'😵') {
            curve(p, {-9, -9}, {0, 0}, {9, 9}, 6);
            curve(p, {-9, 9}, {0, 0}, {9, -9}, 6);
        } else if (is(U"😑😏😒")) {
            if (cp != U'😑') oval(p, -5 * side, 4, 6, 6, ink);
            curve(p, {-10, 0}, {0, 1}, {10, 0}, 4.7);
        } else if (is(U"😌😔😞😓😩😴☺")) {
            curve(p, {-12, -1}, {0, 10}, {12, -1}, 5.2);
        } else if (is(U"😄😁😅😂😊😇🥰😚😙🥲😋😭") || (side == 1 && is(U"😉😘😜"))) {
            curve(p, {-12, 5}, {0, -9}, {12, 5}, 5.6);
        } else {
            const bool big = is(U"🥺🥹😳😜") || (cp == U'🤪' && side == 1);
            const bool tall = is(U"😃😲😯");
            const int rx = big ? 12 : tall ? 8 : 6;
            const int ry = big ? 14 : tall ? 13 : 9;
            if (big) oval(p, 0, 0, 16, 16, Qt::white);
            QLinearGradient eye(0, -ry, 0, ry);
            eye.setColorAt(0, QColor("#2c160c"));
            eye.setColorAt(1, QColor("#733d13"));
            oval(p, 0, 0, rx, ry, eye);
            oval(p, -rx * .28, -ry * .5, big ? 4 : 1.7, big ? 4 : 1.7, gleam);
            if (is(U"🥹🥺")) {
                oval(p, 0, 10, 10, 4, QColor("#7fd6fa"));
                oval(p, 4, 8, 3.2, 1.8, Qt::white);
            }
        }
        p.restore();
    }

    if (is(U"😀😃😄😁😆😅🤣😂🤩")) {
        grin(p, cp == U'😁', is(U"😂🤣"));
    } else if (is(U"😗😘😚😙")) {
        curve(p, {62, 71}, {84, 76}, {65, 83}, 5);
        curve(p, {65, 83}, {84, 90}, {62, 95}, 5);
        if (cp == U'😘') heart(p, 96, 91, .96, 18);
    } else if (is(U"😭😮😯😲😵😴")) {
        const int ry = cp == U'😭' ? 19 : cp == U'😯' ? 8 : 14;
        QLinearGradient inside(0, 70, 0, 103);
        inside.setColorAt(0, QColor("#361607"));
        inside.setColorAt(1, QColor("#91372d"));
        oval(p, 68, 87, ry * .78, ry, inside);
        if (is(U"😭😲")) oval(p, 68, 87 - ry * .64, ry * .49, ry * .22, Qt::white);
    } else if (cp == U'😬') {
        p.setBrush(Qt::white);
        p.setPen(QPen(brown, 2.6));
        p.drawRoundedRect(QRectF(35, 75, 66, 20), 8, 8);
        p.setPen(QPen(QColor("#b7a795"), 1.5));
        p.drawLine(36, 85, 100, 85);
        for (int x = 46; x <= 90; x += 11) p.drawLine(x, 76, x, 94);
        p.setPen(Qt::NoPen);
    } else if (is(U"😛😜😝🤪😍😩😫😦😧")) {
        if (is(U"😩😫😦😧")) {
            p.translate(136, 176);
            p.rotate(180);
            if (is(U"😦😧")) { p.translate(17, 22); p.scale(.75, .75); }
        }
        QPainterPath mouth({38, 73});
        mouth.quadTo(68, 83, 98, 73);
        mouth.cubicTo(91, 109, 45, 109, 38, 73);
        p.fillPath(mouth, ink);
        if (is(U"😛😜😝🤪")) {
            p.setBrush(QColor("#f95e79"));
            p.drawRoundedRect(QRectF(52, 83, 32, 30), 13, 12);
            curve(p, {68, 84}, {68, 92}, {68, 96}, 2, QColor("#b22b4d"));
        }
    } else if (cp == U'🤐') {
        curve(p, {38, 85}, {68, 83}, {98, 85}, 9, QColor("#4a3831"));
        for (int i = 39; i < 98; i += 6)
            curve(p, {qreal(i), 81}, {qreal(i), 84}, {qreal(i), 88}, 2, QColor("#ddd7d0"));
        p.setBrush(QColor("#a2978b"));
        p.drawRoundedRect(QRectF(90, 81, 13, 23), 4, 4);
        oval(p, 96, 98, 3, 3, ink);
    } else if (cp == U'😕') {
        curve(p, {54, 92}, {56, 81}, {77, 84}, 5);
    } else if (is(U"😐😑😒🫤🤨🙄")) {
        curve(p, {49, 85}, {68, cp == U'🫤' ? 80. : 85.}, {87, cp == U'🫤' ? 75. : 85.}, 5);
    } else if (is(U"😔😟🙁☹🥺😢😖😣😞😓😡😠")) {
        const int w = is(U"😔🥺") ? 10 : cp == U'☹' ? 30 : 21;
        curve(p, {68. - w, 94}, {68, cp == U'☹' ? 57. : 75.}, {68. + w, 94}, 5);
    } else if (cp != U'😶') {
        const int w = is(U"😊🥰☺😋") ? 29 : 22;
        curve(p, {68. - w, 79}, {68, 108}, {68. + w, cp == U'😏' ? 70. : 79.}, 5.3);
    }
    if (is(U"😂🤣")) {
        drop(p, 20, 72, 43);
        drop(p, 116, 72, -43);
    }
    if (is(U"😅😓")) drop(p, 112, 33, -10);
    if (is(U"🥲😢")) drop(p, 99, 77, -9);
    if (cp == U'😴') {
        p.setPen(QPen(QColor("#2278ce"), 4.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        for (int i = 0; i < 3; ++i) {
            const QPointF a(83 + 13*i, 28 - 13*i);
            const int w = 8 + 5*i;
            p.drawPolyline(QPolygonF{a, a + QPointF(w, 0), a + QPointF(0, w), a + QPointF(w, w)});
        }
    }
    if (cp == U'😋') {
        oval(p, 90, 92, 9, 12, QColor("#f35770"));
        curve(p, {89, 84}, {93, 88}, {93, 93}, 2, QColor("#ba2344"));
    }
    if (cp == U'🥰') {
        heart(p, 20, 33, .71, -20);
        heart(p, 113, 62, .78, 20);
        heart(p, 37, 106, .61, -8);
    }
    if (cp == U'😇') {
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor("#3797ff"), 8));
        p.drawEllipse(QPointF(68, 9), 51., 12.);
        p.setPen(QPen(QColor("#b4faff"), 3));
        p.drawEllipse(QPointF(68, 8), 51., 12.);
    }
    p.end();
    return img.scaled(136, 128, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
}

// Give the rest of the set a consistent top light, including the Noto-only
// sequences. A blurred alpha mask supplies the edge highlights and shading.
QImage finish(const QImage &source, bool fallback) {
    QImage img(136, 128, QImage::Format_ARGB32);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.drawImage(fallback ? QRect(0, 0, 136, 128) : QRect(4, 0, 128, 128), source);
    p.end();
    const QImage mask = img.scaled(20, 19, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                           .scaled(img.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    const double strength = fallback ? 1.0 : .46;
    for (int y = 0; y < img.height(); ++y) {
        auto row = reinterpret_cast<QRgb *>(img.scanLine(y));
        for (int x = 0; x < img.width(); ++x) {
            const QRgb px = row[x];
            if (!qAlpha(px)) continue;
            const int above = qAlpha(mask.pixel(std::max(0, x - 2), std::max(0, y - 4)));
            const int below = qAlpha(mask.pixel(std::min(135, x + 2), std::min(127, y + 4)));
            const double rim = (below - above) / 255.;
            const double light = strength * (.37 * rim + .12 * (1 - y / 64.));
            const auto shade = [light](int v) {
                return std::clamp(qRound(v + light * (light > 0 ? 255 - v : v)), 0, 255);
            };
            row[x] = qRgba(shade(qRed(px)), shade(qGreen(px)), shade(qBlue(px)), qAlpha(px));
        }
    }
    return img;
}
} // namespace

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    QTextStream jobs(stdin);
    int custom = 0, fluent = 0, fallback = 0;
    while (!jobs.atEnd()) {
        const auto fields = jobs.readLine().split('\t');
        if (fields.size() != 4) return 1;
        const auto &key = fields[0], &input = fields[1], &output = fields[2];
        // Never substitute a base face for a multi-codepoint sequence.
        QImage glyph = key.contains('-') ? QImage() : face(key.toUInt(nullptr, 16));
        if (glyph.isNull()) {
            QImage source(input);
            if (source.isNull()) {
                qCritical("Cannot read %s (check qt6-imageformats)", qPrintable(input));
                return 1;
            }
            if (fields[3] == "1") {
#if QT_VERSION >= QT_VERSION_CHECK(6, 9, 0)
                source.flip(Qt::Horizontal);
#else
                source = source.mirrored(true, false);
#endif
            }
            glyph = finish(source, input == output);
            if (input == output) ++fallback;
            else ++fluent;
        } else ++custom;
        if (!glyph.save(output, "PNG")) {
            qCritical("Cannot write %s", qPrintable(output));
            return 1;
        }
    }
    qInfo("Pers Color Emoji: %d custom, %d Fluent, %d styled fallback glyphs.",
          custom, fluent, fallback);
}
