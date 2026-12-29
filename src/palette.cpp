#include "palette.h"
#include <QRegularExpression>
#include <algorithm>
#include <cmath>

QHash<QString, QString> Palette::parseFlatToml(const QString &text)
{
    static const QRegularExpression line(
        QStringLiteral(R"(^\s*([A-Za-z0-9_-]+)\s*=\s*(?:"([^"]*)\"|'([^']*)'))"));
    QHash<QString, QString> values;
    const auto lines = text.split(u'\n');
    for (const QString &l : lines) {
        // A table header ends the palette: later keys belong to something else.
        if (l.trimmed().startsWith(u'['))
            break;
        const auto m = line.match(l);
        if (m.hasMatch())
            values.insert(m.captured(1), m.captured(2) + m.captured(3));
    }
    return values;
}

QColor Palette::mix(const QColor &a, const QColor &b, double t)
{
    return QColor::fromRgbF(a.redF() + (b.redF() - a.redF()) * t,
                            a.greenF() + (b.greenF() - a.greenF()) * t,
                            a.blueF() + (b.blueF() - a.blueF()) * t);
}

static double luminance(const QColor &c)
{
    const auto channel = [](double v) {
        return v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * channel(c.redF()) + 0.7152 * channel(c.greenF()) + 0.0722 * channel(c.blueF());
}

double Palette::contrast(const QColor &a, const QColor &b)
{
    const double x = luminance(a), y = luminance(b);
    return (std::max(x, y) + 0.05) / (std::min(x, y) + 0.05);
}

Palette Palette::fromToml(const QString &text)
{
    const auto values = parseFlatToml(text);
    const auto pick = [&](std::initializer_list<const char *> keys, const QColor &fallback) {
        for (const char *key : keys) {
            const QColor c(values.value(QString::fromLatin1(key)));
            if (c.isValid())
                return c;
        }
        return fallback;
    };

    Palette p;
    p.background = pick({"background"}, QColor(0x1a, 0x1b, 0x26));
    p.foreground = pick({"foreground"}, luminance(p.background) < 0.2 ? QColor(0xc0, 0xca, 0xf5)
                                                                     : QColor(0x22, 0x22, 0x22));
    p.dark = luminance(p.background) < luminance(p.foreground);
    p.accent = pick({"accent", "blue", "color4"}, p.foreground);
    p.red = pick({"red", "color1"}, QColor(0xf7, 0x76, 0x8e));
    p.green = pick({"green", "color2"}, QColor(0x9e, 0xce, 0x6a));
    p.yellow = pick({"yellow", "color3"}, QColor(0xe0, 0xaf, 0x68));
    p.surface = mix(p.background, p.foreground, 0.07);
    p.line = mix(p.background, p.foreground, 0.24);

    // The theme's own "muted" is often a border colour, too faint to read, so
    // secondary text is taken from the foreground and kept above 4.5:1.
    double t = 0.34;
    p.muted = mix(p.foreground, p.background, t);
    while (contrast(p.muted, p.background) < 4.5 && t > 0.0) {
        t -= 0.04;
        p.muted = mix(p.foreground, p.background, std::max(t, 0.0));
    }
    p.onAccent = contrast(p.background, p.accent) >= contrast(p.foreground, p.accent)
        ? p.background : p.foreground;
    return p;
}
