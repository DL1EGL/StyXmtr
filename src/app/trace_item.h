// A small spectrum with waterfall from a byte sequence - for the Detail view
// (IF around the VFO, AF) and the beacon waterfall, as in LogRunner's
// DetailView.svelte and BeaconWaterfall.svelte.
//
// Each new sequence (property points) is written once as a row into the
// waterfall and drawn as a line. A byte is either a dB value (dbBase + byte *
// dbStep, shown between bottomDb and bottomDb + rangeDb) or already a fraction
// (byte / maxLevel) if dbStep is 0.
#pragma once

#include <QColor>
#include <QImage>
#include <QQuickPaintedItem>
#include <QVariantList>

#include <array>
#include <vector>
#include <QtQml/qqmlregistration.h>

namespace styxmtr::app {

class TraceItem : public QQuickPaintedItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(Trace)

    Q_PROPERTY(QByteArray points READ points WRITE setPoints NOTIFY pointsChanged)
    Q_PROPERTY(double maxLevel MEMBER maxLevel_ NOTIFY styleChanged)
    Q_PROPERTY(double dbBase MEMBER dbBase_ NOTIFY styleChanged)
    Q_PROPERTY(double dbStep MEMBER dbStep_ NOTIFY styleChanged)
    Q_PROPERTY(double bottomDb MEMBER bottomDb_ NOTIFY styleChanged)
    Q_PROPERTY(double rangeDb MEMBER rangeDb_ NOTIFY styleChanged)
    // Vertical line (VFO, expected beacon) as a fraction of the width; < 0 = none.
    Q_PROPERTY(double marker MEMBER marker_ NOTIFY styleChanged)
    Q_PROPERTY(bool markerDashed MEMBER markerDashed_ NOTIFY styleChanged)
    // Continuous line in the middle of the data (beacon waterfall: centre frequency like
    // the VFO line in the main waterfall); transparent = none. Lies beneath marker.
    Q_PROPERTY(QColor centerColor MEMBER centerColor_ NOTIFY styleChanged)
    // Colour of the line (gold by default) and a semi-transparent passband from/to
    // (fractions like marker, -1 = none) - in the Detail view as in the main waterfall.
    Q_PROPERTY(QColor markerColor MEMBER markerColor_ NOTIFY styleChanged)
    Q_PROPERTY(double passFrom MEMBER passFrom_ NOTIFY styleChanged)
    Q_PROPERTY(double passTo MEMBER passTo_ NOTIFY styleChanged)
    // Where the signals of the digital modes belong (fine tuning view, USB-D and LSB-D):
    // [{low, high, reach, color}], the edges of the signal and how far off it may be,
    // as fractions like marker. Not in the spectrogram.
    Q_PROPERTY(QVariantList guides MEMBER guides_ NOTIFY styleChanged)
    // "all", "spectrum", "waterfall" or "spectrogram" (AF: frequency vertical,
    // time horizontal, newest column on the right).
    Q_PROPERTY(QString view MEMBER view_ NOTIFY styleChanged)
    // Frequency at the top edge of the spectrogram in Hz, for the scale on the left.
    Q_PROPERTY(double spanHz MEMBER spanHz_ NOTIFY styleChanged)
    // Reserve of rows; the spectrogram shows at most this many columns.
    Q_PROPERTY(int historyRows READ historyRows CONSTANT)
    // Fraction of the height for the spectrum when both are visible.
    Q_PROPERTY(double split MEMBER split_ NOTIFY styleChanged)
    Q_PROPERTY(int rows READ rows NOTIFY pointsChanged)
    // Smoothing of the curve as in the large waterfall; 1 = off. If smoothKey
    // changes (centre of the IF after tuning), it starts over.
    Q_PROPERTY(double smoothing MEMBER smoothing_ NOTIFY styleChanged)
    Q_PROPERTY(double smoothKey MEMBER smoothKey_ NOTIFY styleChanged)
    // Colour scheme (Bandscope > Colors): "def1" to "def3", "spectravue", "user:<name>" or
    // "preview" (scope_schemes.h).
    Q_PROPERTY(QString colors READ colors WRITE setColors NOTIFY styleChanged)
    // Shown section as fractions of the delivered width (span slider of the
    // Detail view); the marker remains a fraction of the whole width.
    Q_PROPERTY(double viewFrom MEMBER viewFrom_ NOTIFY styleChanged)
    Q_PROPERTY(double viewTo MEMBER viewTo_ NOTIFY styleChanged)
    // Dragging the VFO line in the Detail view: centerHz is the centre of the
    // delivered data and widthHz their width. With anchorHz > 0 curve and rows are
    // drawn where they belong around that frequency, however far the VFO has moved
    // since; 0 = around the VFO as always.
    Q_PROPERTY(double centerHz MEMBER centerHz_ NOTIFY styleChanged)
    Q_PROPERTY(double anchorHz MEMBER anchorHz_ NOTIFY styleChanged)
    Q_PROPERTY(double widthHz MEMBER widthHz_ NOTIFY styleChanged)
    // Colour tracking of the waterfall per frame (PlutoTRX: Detail 0.06); 0 = off
    // (beacon waterfall: the levels apply directly).
    Q_PROPERTY(double adaptRate MEMBER adaptRate_ NOTIFY styleChanged)
    // With colour tracking: true follows noise and signals (floor 2 dB below the
    // noise, ceiling at least 25 dB above), false spans bottomDb to bottomDb +
    // rangeDb like the curve.
    Q_PROPERTY(bool autoLevels READ autoLevels WRITE setAutoLevels NOTIFY styleChanged)
    // Number of the frame (Detail view: if_seq/audio_seq); -1 = none, then a
    // frame counts as new when the values change. With a number, an identical
    // frame counts too: silence in RADE delivers many identical frames, and
    // without a number the curve stayed up and the waterfall stood still.
    Q_PROPERTY(double frame READ frame WRITE setFrame NOTIFY pointsChanged)

public:
    explicit TraceItem(QQuickItem* parent = nullptr);

    QByteArray points() const { return points_; }
    void setPoints(const QByteArray& points);
    double frame() const { return frame_; }
    void setFrame(double frame);
    QString colors() const { return colors_; }
    void setColors(const QString& colors);
    bool autoLevels() const { return autoLevels_; }
    // Colour level 0..255 of a stored row (age 0 = newest) and column; -1 outside.
    int historyStage(int age, int column) const;
    void setAutoLevels(bool on);
    int rows() const { return rows_; }
    // How many rows the last frame showed: one per device pixel of the height.
    int shownRows() const { return shownRows_; }
    static int historyRows();

    Q_INVOKABLE void clear();

    void paint(QPainter* painter) override;

Q_SIGNALS:
    void pointsChanged();
    void styleChanged();

protected:
    void updatePolish() override;

private:
    double fractionOf(double level) const;
    // How far data around `hz` lie from the anchor, as a fraction of their width.
    double shiftOf(double hz) const;
    void schedule();
    void commitRow();
    void paintGuides(QPainter* painter, const QRectF& all, double from, double to) const;
    void paintSpectrogram(QPainter* painter, const QRectF& all, double from, double to);

    QByteArray points_;
    void buildPalette();
    // New palette, also for the rows already drawn.
    void recolor();
    QImage history_; // ring: row next_ is the next one to be written
    std::vector<unsigned char> stages_; // level 0..255 per pixel of the ring
    std::array<QRgb, 256> palette_{};
    QString colors_ = QStringLiteral("def1");
    QColor curveColor_;
    QString curveFill_; // of the scheme: gradient, solid or line
    int next_ = 0;
    int rows_ = 0;
    int shownRows_ = 0;
    bool rowPending_ = false;  // a row waits for the polish before the next frame
    bool queuedPending_ = false; // ... or, without a shown window, for the event loop
    double frame_ = -1.0;
    double lastFrame_ = -1.0;
    bool pointsDirty_ = false;
    std::vector<float> curve_; // smoothed curve for points_
    double smoothing_ = 1.0;
    double smoothKey_ = 0.0;
    double curveKey_ = 0.0;
    double maxLevel_ = 255.0;
    double dbBase_ = 0.0;
    double dbStep_ = 0.0;
    double bottomDb_ = -120.0;
    double rangeDb_ = 60.0;
    double marker_ = -1.0;
    bool markerDashed_ = false;
    QColor markerColor_{255, 200, 87};
    QColor centerColor_{Qt::transparent};
    double passFrom_ = -1.0;
    double passTo_ = -1.0;
    QVariantList guides_;
    QString view_ = QStringLiteral("all");
    double split_ = 0.38;
    double spanHz_ = 0.0;
    double viewFrom_ = 0.0;
    double viewTo_ = 1.0;
    double centerHz_ = 0.0;
    double anchorHz_ = 0.0;
    double widthHz_ = 0.0;
    double curveHz_ = 0.0;     // centre of curve_
    std::vector<double> rowHz_; // centre per row of the ring
    double adaptRate_ = 0.0;
    double adaptFloor_ = 0.0;   // fractions 0..1
    double adaptCeiling_ = 1.0;
    bool adaptFresh_ = true;
    bool autoLevels_ = true;
};

// The AF as a waveform like an oscilloscope: per column minimum and maximum
// (two int16, little endian, 32767 = full scale), ten divisions wide.
class WaveItem : public QQuickPaintedItem {
    Q_OBJECT
    QML_NAMED_ELEMENT(Wave)

    Q_PROPERTY(QByteArray wave READ wave WRITE setWave NOTIFY waveChanged)
    // Full deflection up and down, as a fraction of full scale (level 0 dB = 1).
    Q_PROPERTY(double fullScale MEMBER fullScale_ NOTIFY styleChanged)
    Q_PROPERTY(bool triggered MEMBER triggered_ NOTIFY styleChanged)

public:
    explicit WaveItem(QQuickItem* parent = nullptr);
    QByteArray wave() const { return wave_; }
    void setWave(const QByteArray& wave);
    void paint(QPainter* painter) override;

Q_SIGNALS:
    void waveChanged();
    void styleChanged();

private:
    QByteArray wave_;
    double fullScale_ = 1.0;
    bool triggered_ = false;
};

} // namespace styxmtr::app
