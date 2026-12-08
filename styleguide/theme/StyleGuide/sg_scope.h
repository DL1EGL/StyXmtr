// SgScope: spectrum and waterfall in one item, following STYLEGUIDE.md
// section 5. Independent implementation of the StyXmtr drawing rules
// (waterfall_item.cpp), without its code; it is fed with levels
// 0..160 (one step = one colour step of the colormap).
#pragma once

#include <QImage>
#include <QQuickPaintedItem>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include <array>
#include <vector>

class SgScope : public QQuickPaintedItem {
    Q_OBJECT
    QML_ELEMENT

    // Share of the height taken by the spectrum (StyXmtr default 0.35).
    Q_PROPERTY(double spectrumFraction MEMBER spectrumFraction_ NOTIFY changed)
    // Level range of the spectrum in dB (default 60).
    Q_PROPERTY(double rangeDb MEMBER rangeDb_ NOTIFY changed)
    // Where S9 lies: dB below the top edge; NaN = no level scale.
    Q_PROPERTY(double s9BelowDb MEMBER s9BelowDb_ NOTIFY changed)
    // "s", "dbm", "dbuv" or empty.
    Q_PROPERTY(QString unit MEMBER unit_ NOTIFY changed)
    // 0 nothing, 1 S, 2 dBm, 3 dBuV, 4 frequency (default 4).
    Q_PROPERTY(int peakLabel MEMBER peakLabel_ NOTIFY changed)
    Q_PROPERTY(double vfoHz MEMBER vfoHz_ NOTIFY changed)
    Q_PROPERTY(QString vfoName MEMBER vfoName_ NOTIFY changed)
    Q_PROPERTY(double splitHz MEMBER splitHz_ NOTIFY changed)
    Q_PROPERTY(QString splitName MEMBER splitName_ NOTIFY changed)
    Q_PROPERTY(QString mode MEMBER mode_ NOTIFY changed)
    Q_PROPERTY(double filterWidthHz MEMBER filterWidthHz_ NOTIFY changed)
    // Curve smoothing: 1 off, 0.5 light, 0.3 medium, 0.15 strong.
    Q_PROPERTY(double smoothing MEMBER smoothing_ NOTIFY changed)

public:
    explicit SgScope(QQuickItem* parent = nullptr);

    // One pass: level per column 0..160, edges in Hz, peaks as column index.
    Q_INVOKABLE void addSweep(const QVariantList& levels, double lowHz, double highHz,
                              const QVariantList& peaks = {});
    Q_INVOKABLE void clear();

    void paint(QPainter* painter) override;

    static constexpr int kMaxLevel = 160;
    static constexpr int kHistoryRows = 2160;

Q_SIGNALS:
    void changed();

private:
    void paintSpectrum(QPainter* painter, const QRectF& area);
    void paintWaterfall(QPainter* painter, const QRectF& area);
    void paintMarkers(QPainter* painter, const QRectF& area);
    void paintMarkerLabel(QPainter* painter, const QRectF& area, double x, const QString& text);
    void paintScale(QPainter* painter, const QRectF& area);
    void paintLevels(QPainter* painter, const QRectF& area);
    void paintPeaks(QPainter* painter, const QRectF& area);
    void renderRow(int row);
    double xOf(double hz) const;

    double spectrumFraction_ = 0.35;
    double rangeDb_ = 60.0;
    double s9BelowDb_ = qQNaN();
    QString unit_;
    int peakLabel_ = 4;
    double vfoHz_ = 0.0;
    QString vfoName_;
    double splitHz_ = 0.0;
    QString splitName_;
    QString mode_;
    double filterWidthHz_ = 0.0;
    double smoothing_ = 1.0;

    double lowHz_ = 0.0;
    double highHz_ = 0.0;
    std::vector<unsigned char> last_;
    std::vector<float> curve_;
    std::vector<int> peaks_;
    std::vector<unsigned char> levels_; // kHistoryRows x levelsWidth_, already colour steps
    int levelsWidth_ = 0;
    int newestRow_ = 0;
    double wfFloor_ = 0.0;
    double wfCeiling_ = kMaxLevel;
    QImage history_;
    std::array<QRgb, kMaxLevel + 1> palette_{};
};
