#pragma once
#include <QColor>
#include <QHash>
#include <QString>

// The colours of one Omarchy theme, reduced to the roles the interface uses.
struct Palette {
    QColor background, surface, line, foreground, muted;
    QColor accent, onAccent, red, green, yellow;
    bool dark = true;

    // Reads colors.toml. Understands both the Omarchy 4 names (red, muted,
    // lighter_background) and the older numbered ones (color1, color8).
    // Anything missing or unreadable is derived from what is there.
    static Palette fromToml(const QString &text);
    static QHash<QString, QString> parseFlatToml(const QString &text);
    static double contrast(const QColor &a, const QColor &b);
    static QColor mix(const QColor &a, const QColor &b, double amountOfB);
};
