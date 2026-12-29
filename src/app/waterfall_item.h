// Spectrum and waterfall - an element for QML.
//
// Each row from the rig (level 0..160 per column) is written exactly once into
// an image that serves as a ring; two sections of it are drawn, so that nothing
// has to be moved. The switch to a GPU texture with a shader comes when the Pi
// demands it - the interface to QML stays the same.
#pragma once

#include <QElapsedTimer>
#include <QImage>
#include <QPointer>
#include <QQuickPaintedItem>
#include <QVariantMap>

#include <vector>
#include <QtQml/qqmlregistration.h>

#include <array>
#include <limits>

#include "app/radio.h"

namespace styxmtr::app {

class WaterfallItem : public QQuickPaintedItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(Waterfall)

    Q_PROPERTY(styxmtr::app::Radio* radio READ radio WRITE setRadio NOTIFY radioChanged)
    // Fraction of the height for the spectrum on top; the rest is waterfall.
    Q_PROPERTY(double spectrumFraction READ spectrumFraction WRITE setSpectrumFraction NOTIFY layoutChanged)
    Q_PROPERTY(double vfoHz READ vfoHz WRITE setVfoHz NOTIFY markersChanged)
    Q_PROPERTY(QString mode READ mode WRITE setMode NOTIFY markersChanged)
    Q_PROPERTY(double lowHz READ lowHz NOTIFY edgesChanged)
    Q_PROPERTY(double highHz READ highHz NOTIFY edgesChanged)
    Q_PROPERTY(int rows READ rows NOTIFY rowsChanged)
    // Smoothing of the curve (Settings / Display): 1 = off, smaller = calmer.
    Q_PROPERTY(double smoothing MEMBER smoothing_ NOTIFY markersChanged)
    // Colour scheme (Bandscope > Colors): "def1" to "def3", "spectravue", "user:<name>" or
    // "preview" (scope_schemes.h).
    Q_PROPERTY(QString colors READ colors WRITE setColors NOTIFY colorsChanged)
    // Label of the level axis: "s", "dbm", "dbuv" or empty (none).
    Q_PROPERTY(QString unit MEMBER unit_ NOTIFY markersChanged)
    // What is shown next to a peak: 0 nothing, 1 S, 2 dBm, 3 dBuV, 4 frequency.
    Q_PROPERTY(int peakLabel MEMBER peakLabel_ NOTIFY markersChanged)
    // Letter of the active VFO on the VFO line ("A"/"B", empty = none), and in
    // split the frequency and the letter of the transmitting VFO (0 = no split).
    Q_PROPERTY(QString vfoName MEMBER vfoName_ NOTIFY markersChanged)
    Q_PROPERTY(double splitHz MEMBER splitHz_ NOTIFY markersChanged)
    Q_PROPERTY(QString splitName MEMBER splitName_ NOTIFY markersChanged)
    // The receive filter in Hz around the VFO (filter_low/filter_high of the rig),
    // drawn like in the Detail view; equal values = no filter shown.
    Q_PROPERTY(double passLowHz MEMBER passLowHz_ NOTIFY markersChanged)
    Q_PROPERTY(double passHighHz MEMBER passHighHz_ NOTIFY markersChanged)
    // Waterfall speed (only the waterfall, not the spectrum): rows per frame -
    // 2 fast, 1 medium, 0.5 slow (the average of two frames). The spectrum shows
    // every frame.
    Q_PROPERTY(double rowsPerSweep MEMBER rowsPerSweep_ NOTIFY markersChanged)
    // Max Hold as on the IC-7300: hold time in ms, 0 = off, -1 = permanent. Each
    // column holds its maximum for this long; after that it jumps to the current
    // level (like PeakHold.qml, without decay).
    Q_PROPERTY(int holdMs READ holdMs WRITE setHoldMs NOTIFY holdChanged)
    // If the level scale changes (ref. level, range), the held line no longer
    // fits: a new value clears it.
    Q_PROPERTY(QString holdScale READ holdScale WRITE setHoldScale NOTIFY holdChanged)
    // Max Hold from the smoothed curve instead of the raw frames: the line then
    // lies close to the curve. Off by default.
    Q_PROPERTY(bool holdSmoothed READ holdSmoothed WRITE setHoldSmoothed NOTIFY holdChanged)
    // While the zoomed view is being moved: the waterfall is empty and takes no
    // rows, the spectrum keeps running. Set back, it starts anew.
    Q_PROPERTY(bool paused READ paused WRITE setPaused NOTIFY pausedChanged)
    // Colour map of the waterfall: true follows the noise and the signals by
    // itself, false spans exactly ref. level and range like the spectrum.
    Q_PROPERTY(bool autoLevels MEMBER autoLevels_ NOTIFY markersChanged)
    // Height of the S9 line in the element, as drawn; NaN when there is none
    // (no absolute unit, no S9 reference, or the line lies outside the spectrum).
    // The line can be dragged to spread the level scale (Main.qml).
    Q_PROPERTY(double s9Y READ s9Y NOTIFY levelsChanged)

public:
    explicit WaterfallItem(QQuickItem* parent = nullptr);

    Radio* radio() const { return radio_; }
    void setRadio(Radio* radio);
    double spectrumFraction() const { return spectrumFraction_; }
    void setSpectrumFraction(double fraction);
    double vfoHz() const { return vfoHz_; }
    void setVfoHz(double hz);
    QString mode() const { return mode_; }
    void setMode(const QString& mode);
    double lowHz() const { return lowHz_; }
    double highHz() const { return highHz_; }
    int rows() const { return rows_; }
    bool paused() const { return paused_; }
    void setPaused(bool paused);
    // How many rows the last frame showed: one per device pixel of the height.
    int shownRows() const { return shownRows_; }
    int holdMs() const { return holdMs_; }
    void setHoldMs(int ms);
    QString holdScale() const { return holdScale_; }
    void setHoldScale(const QString& scale);
    bool holdSmoothed() const { return holdSmoothed_; }
    void setHoldSmoothed(bool smoothed);
    QString colors() const { return colors_; }
    void setColors(const QString& colors);
    double s9Y() const;

    // Ref. level and range after dragging the S9 line to `y`, from the values when
    // it was grabbed: S9 below the top edge, ref. level and range in dB. Without
    // `shift` the bottom edge stays and the range follows (spreading), with it the
    // range stays and only the ref. level moves. Map with "ref" and "range",
    // rounded to the steps of the controls and held within their limits.
    Q_INVOKABLE QVariantMap s9Drag(double y, bool shift, double s9Below, double ref, double range) const;
    // S9 below the top edge in dB, as last drawn; NaN without an S9 line.
    Q_INVOKABLE double s9BelowDb() const { return s9BelowDb_; }

    // Frequency under an x position of the element; 0 without a row.
    Q_INVOKABLE double hzAt(double x) const;
    // The x position of a frequency.
    Q_INVOKABLE double xOf(double hz) const;
    // Level 0..160 of the column under x in the last row; -1 without a row.
    Q_INVOKABLE int levelAt(double x) const;
    // Held level 0..160 of the column under x; -1 without Max Hold.
    Q_INVOKABLE int holdLevelAt(double x) const;
    // Clear the Max Hold line; it starts over with the next frame.
    Q_INVOKABLE void clearHold();
    // Colour level of a column in the history, 0 = newest row; -1 without a row (for tests).
    int historyLevel(int age, int column) const;

    void paint(QPainter* painter) override;

public Q_SLOTS:
    void addSweep(const QByteArray& points, double lowHz, double highHz);
    void clear();

Q_SIGNALS:
    void radioChanged();
    void layoutChanged();
    void markersChanged();
    void edgesChanged();
    void rowsChanged();
    void holdChanged();
    void colorsChanged();
    void pausedChanged();
    void levelsChanged();

private:
    void paintSpectrum(QPainter* painter, const QRectF& area);
    void paintWaterfall(QPainter* painter, const QRectF& area);
    void paintMarkers(QPainter* painter, const QRectF& area);
    void paintScale(QPainter* painter, const QRectF& area);
    void paintLevels(QPainter* painter, const QRectF& area);
    void paintPeaks(QPainter* painter, const QRectF& area);
    void paintHold(QPainter* painter, const QRectF& area);
    void updateHold(const QByteArray& points);
    // arrow -1/+1: label at the left/right edge with an arrow pointing outwards
    // instead of at x (VFO outside the visible section, zoom).
    void paintMarkerLabel(QPainter* painter, const QRectF& area, double x, const QString& text, int arrow = 0);

    // Reserve of rows. One row is drawn per pixel of the height: a taller
    // waterfall shows more time, not the same time stretched. 2160 is enough for
    // 4K at full height.
    static constexpr int kHistoryRows = 2160;
    int shownRows_ = 0;

    QPointer<Radio> radio_;
    QString unit_;
    QString vfoName_;
    double splitHz_ = 0.0;
    QString splitName_;
    double passLowHz_ = 0.0;
    double passHighHz_ = 0.0;
    int peakLabel_ = 4;
    QList<int> peaks_;
    double s9BelowDb_ = std::numeric_limits<double>::quiet_NaN();
    double rangeDb_ = 60.0;
    double spectrumFraction_ = 0.35;
    double vfoHz_ = 0.0;
    QString mode_;
    double lowHz_ = 0.0;
    double highHz_ = 0.0;
    int rows_ = 0;

    // The levels of each row at full width (ring, kHistoryRows rows), and from
    // them the image at window width: drawing happens without rescaling the
    // width. Previously every frame scaled 2000 x 600 points down with smoothing,
    // a good 20 ms per frame on the Pi.
    // A row is coloured when it is shown, not before: tuning in CENT makes every
    // row of the image out of date with each frame, but only the visible part of
    // the reserve has to be drawn again.
    QByteArray levels_;
    int levelsWidth_ = 0;
    QImage history_;
    std::vector<char> rowDrawn_; // per ring row: history_ holds its current levels
    // Per pixel of history_ the columns beneath it, from (inclusive) and to (exclusive),
    // and the levelsWidth_ they were calculated for.
    std::vector<int> pixelFrom_;
    std::vector<int> pixelTo_;
    int pixelsFor_ = 0;
    int newestRow_ = 0;
    void fitHistory(int pixels);
    void redrawHistory();
    void renderRow(int row);
    void pushRow(const QByteArray& points);
    void shiftHistory(double columns);
    double shiftRest_ = 0.0; // fraction of a column not yet shifted
    double rowsPerSweep_ = 1.0;
    bool paused_ = false;
    bool autoLevels_ = true;
    double rowCredit_ = 0.0;           // accumulated rows
    double wfFloor_ = 0.0;             // colour tracking: floor and ceiling in levels
    double wfCeiling_ = 160.0;
    std::vector<int> rowSum_;          // sum of the frames since the last row
    int rowSweeps_ = 0;
    QByteArray last_;
    std::vector<float> curve_; // smoothed curve for last_
    double smoothing_ = 1.0;
    // Max Hold: per column the maximum from the unsmoothed frames and when it
    // came (ms since clock_). Empty = no line.
    int holdMs_ = 0;
    QString holdScale_;
    bool holdSmoothed_ = false;
    std::vector<unsigned char> hold_;
    std::vector<qint64> holdSince_;
    QElapsedTimer clock_;
    void buildPalette();
    // New palette; the history is drawn again in the new colours.
    void recolor();
    std::array<QRgb, 161> palette_{};
    QString colors_ = QStringLiteral("def1");
    QColor curveColor_;
    QString curveFill_; // of the scheme: gradient, solid or line
};

// The calculation behind WaterfallItem::s9Drag, without the element (for tests).
// `fraction` is the new height of the S9 line in the spectrum, 0 top, 1 bottom.
struct ScopeScale {
    double ref;
    double range;
};
ScopeScale dragS9Scale(double fraction, bool shift, double s9Below, double ref, double range);

} // namespace styxmtr::app
