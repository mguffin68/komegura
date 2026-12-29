#include "palette.h"
#include <QtTest>

class TestPalette : public QObject
{
    Q_OBJECT
private slots:
    void omarchy4Names()
    {
        const auto p = Palette::fromToml(QStringLiteral(
            "mode = \"dark\"\naccent = \"#7aa2f7\"\nbackground = \"#1a1b26\"\n"
            "foreground = \"#a9b1d6\"\nred = \"#f7768e\"\n"));
        QCOMPARE(p.accent, QColor("#7aa2f7"));
        QCOMPARE(p.background, QColor("#1a1b26"));
        QCOMPARE(p.red, QColor("#f7768e"));
        QVERIFY(p.dark);
    }
    void numberedNames()
    {
        const auto p = Palette::fromToml(QStringLiteral(
            "background = '#ffffff'\nforeground = '#000000'\ncolor1 = '#cc0000'\ncolor4 = '#0000cc'\n"));
        QCOMPARE(p.red, QColor("#cc0000"));
        QCOMPARE(p.accent, QColor("#0000cc"));
        QVERIFY(!p.dark);
        QCOMPARE(p.onAccent, QColor("#ffffff"));
    }
    void survivesRubbish()
    {
        for (const auto &text : {QStringLiteral(""), QStringLiteral("background = \"nope\"\n]["),
                                 QStringLiteral("background = \"#777777\"\nforeground = \"#787878\"")}) {
            const auto p = Palette::fromToml(text);
            QVERIFY(p.background.isValid() && p.foreground.isValid() && p.muted.isValid());
        }
    }
    void mutedStaysReadable()
    {
        const auto p = Palette::fromToml(QStringLiteral(
            "background = \"#1a1b26\"\nforeground = \"#a9b1d6\"\nmuted = \"#414868\""));
        QVERIFY(Palette::contrast(p.muted, p.background) >= 4.5);
    }
    void stopsAtTables()
    {
        const auto v = Palette::parseFlatToml(QStringLiteral("accent = \"#111111\"\n[x]\naccent = \"#222222\"\n"));
        QCOMPARE(v.value("accent"), QStringLiteral("#111111"));
    }
};
QTEST_GUILESS_MAIN(TestPalette)
#include "tst_palette.moc"
