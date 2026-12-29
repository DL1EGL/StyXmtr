#include "app/waterfall_item.h"
#include "app/scope_colors.h"
#include "app/scope_schemes.h"
#include "app/spectrum_smoothing.h"

#include <QLocale>
#include <QPainter>
#include <QtEndian>
#include <QPainterPath>
#include <QQuickWindow>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <type_traits>

namespace styxmtr::app {

namespace {

constexpr int kMaxLevel = 160;

constexpr double kAdaptRate = 0.12;    // colour tracking per frame (PlutoTRX ADAPT)
constexpr double kAdaptMinSpanDb = 25.0; // minimum distance floor - ceiling in dB
constexpr double kAdaptBelowDb = 2.0;    // floor this far below the quiet level
constexpr double kSUnitStepDb = 6.0;   // grid: one S unit

// Limits and steps of ref. level and range, as the controls above the band scope
// (Main.qml) and the rig (kScopeRef*, kScopeRange* in pluto_rig.cpp).
constexpr double kRefMin = -20.0;
constexpr double kRefMax = 40.0;
constexpr double kRefStep = 0.5;
constexpr double kRangeMin = 20.0;
constexpr double kRangeMax = 90.0;
constexpr double kRangeStep = 1.0;
// The S9 line is never dragged right to the edge: at the bottom the range would
// have to become endless.
constexpr double kDragEdge = 0.02;

// Quantile of a byte sequence (0..1), without changing the sequence.
double quantile(const QByteArray& points, double q) {
    std::vector<unsigned char> v(points.begin(), points.end());
    if (v.empty()) {
        return 0.0;
    }
    const auto k = std::size_t(std::clamp(q, 0.0, 1.0) * double(v.size() - 1));
    std::nth_element(v.begin(), v.begin() + std::ptrdiff_t(k), v.end());
    return double(v[k]);
}

// Lines of width 1 along the axes, with the same smoothing at fractional positions as
// drawLine(). QPainter sends a smoothed line through its general path renderer, and
// the few lines of the scale took a third of the frame. Here each line is a small
// image, a few device pixels wide, with the share of the line in every pixel.
void axisLine(QPainter* painter, double at, double from, double to, const QColor& color, Qt::Orientation direction) {
    const QTransform device = painter->deviceTransform(); // only scaled and shifted
    const bool upright = direction == Qt::Vertical;
    const QRectF line = device.mapRect(upright ? QRectF(at - 0.5, from, 1.0, to - from)
                                               : QRectF(from, at - 0.5, to - from, 1.0));
    const double low = upright ? line.left() : line.top();
    const double high = upright ? line.right() : line.bottom();
    const int first = int(std::floor(low));
    const int across = std::max(1, int(std::ceil(high)) - first);
    const int start = int(std::lround(upright ? line.top() : line.left()));
    const int along = int(std::lround(upright ? line.bottom() : line.right())) - start;
    if (along <= 0) {
        return;
    }
    // The format of QQuickPaintedItem's own image: blending needs no conversion.
    QImage image(upright ? QSize(across, along) : QSize(along, across), QImage::Format_RGBA8888_Premultiplied);
    QList<QRgb> shares(across);
    for (int i = 0; i < across; ++i) {
        const double part = std::min(high, first + i + 1.0) - std::max(low, double(first + i));
        QColor shade = color;
        shade.setAlphaF(float(color.alphaF() * std::clamp(part, 0.0, 1.0)));
        shares[i] = qToBigEndian(qPremultiply(shade.rgba()) << 8 | quint32(shade.alpha()));
    }
    for (int y = 0; y < image.height(); ++y) {
        auto* row = reinterpret_cast<QRgb*>(image.scanLine(y));
        if (upright) {
            std::copy(shares.cbegin(), shares.cend(), row);
        } else {
            std::fill_n(row, along, shares[y]);
        }
    }
    painter->save();
    painter->resetTransform();
    painter->drawImage(upright ? QPoint(first, start) : QPoint(start, first), image);
    painter->restore();
}

void uprightLine(QPainter* painter, double x, const QRectF& area, const QColor& color) {
    axisLine(painter, x, area.top(), area.bottom(), color, Qt::Vertical);
}

void levelLine(QPainter* painter, double y, double left, double right, const QColor& color) {
    axisLine(painter, y, left, right, color, Qt::Horizontal);
}

// A tick spacing that yields about `wanted` divisions: 1, 2 or 5 times 10^n.
double niceStep(double span, int wanted) {
    const double raw = span / std::max(wanted, 1);
    const double power = std::pow(10.0, std::floor(std::log10(raw)));
    for (double factor : {1.0, 2.0, 5.0, 10.0}) {
        if (factor * power >= raw) {
            return factor * power;
        }
    }
    return 10.0 * power;
}

} // namespace

WaterfallItem::WaterfallItem(QQuickItem* parent) : QQuickPaintedItem(parent) {
    setAntialiasing(true);
    setOpaquePainting(true);
    setFillColor(QColor(6, 10, 26)); // the background, filled before paint()
    // An own scheme was saved or deleted, or the preview changed: take the new colours.
    const auto follow = [this] {
        if (ScopeSchemes::followsSchemes(colors_)) {
            recolor();
        }
    };
    connect(ScopeSchemes::instance(), &ScopeSchemes::changed, this, follow);
    connect(ScopeSchemes::instance(), &ScopeSchemes::previewChanged, this, follow);
    // Markers and filter also when paused, when no new frame repaints.
    connect(this, &WaterfallItem::markersChanged, this, [this] { update(); });
    // The S9 line moves with the unit, the divider and the height as well.
    connect(this, &WaterfallItem::markersChanged, this, &WaterfallItem::levelsChanged);
    connect(this, &WaterfallItem::layoutChanged, this, &WaterfallItem::levelsChanged);
    connect(this, &QQuickItem::heightChanged, this, &WaterfallItem::levelsChanged);
    buildPalette();
    clock_.start();
}

void WaterfallItem::buildPalette() {
    const ScopePalette scheme = ScopeSchemes::instance()->palette(colors_);
    for (int level = 0; level <= kMaxLevel; ++level) {
        palette_[std::size_t(level)] = paletteAt(scheme, double(level) / kMaxLevel);
    }
    curveColor_ = scheme.curve;
    curveFill_ = scheme.fill;
}

void WaterfallItem::setColors(const QString& colors) {
    if (colors == colors_) {
        return;
    }
    colors_ = colors;
    recolor();
}

void WaterfallItem::recolor() {
    buildPalette();
    redrawHistory(); // on the next paint, from the levels in the new colours
    Q_EMIT colorsChanged();
    update();
}

void WaterfallItem::setRadio(Radio* radio) {
    if (radio_ == radio) {
        return;
    }
    if (radio_) {
        disconnect(radio_, nullptr, this, nullptr);
    }
    radio_ = radio;
    if (radio_) {
        connect(radio_, &Radio::sweep, this, &WaterfallItem::addSweep);
    }
    Q_EMIT radioChanged();
}

void WaterfallItem::setSpectrumFraction(double fraction) {
    fraction = std::clamp(fraction, 0.05, 0.95);
    if (fraction != spectrumFraction_) {
        spectrumFraction_ = fraction;
        Q_EMIT layoutChanged();
        update();
    }
}

void WaterfallItem::setVfoHz(double hz) {
    if (hz != vfoHz_) {
        vfoHz_ = hz;
        Q_EMIT markersChanged();
        update();
    }
}

void WaterfallItem::setMode(const QString& mode) {
    if (mode != mode_) {
        mode_ = mode;
        Q_EMIT markersChanged();
        update();
    }
}

void WaterfallItem::clear() {
    history_ = QImage();
    levels_.clear();
    levelsWidth_ = 0;
    last_.clear();
    curve_.clear();
    hold_.clear();
    holdSince_.clear();
    rowSum_.clear();
    rowSweeps_ = 0;
    rowCredit_ = 0.0;
    wfFloor_ = 0.0;
    wfCeiling_ = double(kMaxLevel);
    rows_ = 0;
    Q_EMIT rowsChanged();
    update();
}

void WaterfallItem::setPaused(bool paused) {
    if (paused == paused_) {
        return;
    }
    paused_ = paused;
    if (paused_ && levelsWidth_ > 0) {
        // Empty: all rows at level 0, the darkest colour, as after a new span.
        std::fill(levels_.begin(), levels_.end(), char(0));
        redrawHistory();
        rowSum_.clear();
        rowSweeps_ = 0;
        rowCredit_ = 0.0;
        shiftRest_ = 0.0;
        update();
    }
    Q_EMIT pausedChanged();
}

void WaterfallItem::addSweep(const QByteArray& points, double lowHz, double highHz) {
    if (points.isEmpty() || !(highHz > lowHz)) {
        return;
    }
    const int width = int(points.size());
    // New width or new span: the old rows no longer fit beneath it.
    const bool spanChanged = std::abs((highHz - lowHz) - (highHz_ - lowHz_)) > 0.5;
    if (levelsWidth_ != width || spanChanged) {
        levelsWidth_ = width;
        levels_ = QByteArray(qsizetype(width) * kHistoryRows, '\0');
        redrawHistory();
        newestRow_ = 0;
        rowSum_.clear();
        rowSweeps_ = 0;
        rowCredit_ = 0.0;
        wfFloor_ = 0.0; // settle anew
        wfCeiling_ = double(kMaxLevel);
        shiftRest_ = 0.0;
    } else if (lowHz != lowHz_) {
        // Same span, different position (CENT, tuned): the history moves along,
        // otherwise old traces would sit next to their frequency.
        shiftHistory((lowHz - lowHz_) / ((highHz - lowHz) / double(width)));
    }
    if (lowHz != lowHz_ || highHz != highHz_) {
        curve_.clear(); // new section: the old curve no longer fits
        hold_.clear();  // and the held line likewise
        lowHz_ = lowHz;
        highHz_ = highHz;
        Q_EMIT edgesChanged();
    }
    // Waterfall: average the frames since the last row, rows according to speed.
    // Paused (view being moved): no rows and no colour tracking; the spectrum goes on.
    if (!paused_) {
        rowSum_.resize(std::size_t(width), 0);
        for (int i = 0; i < width; ++i) {
            rowSum_[std::size_t(i)] += static_cast<unsigned char>(points[i]);
        }
        ++rowSweeps_;
        rowCredit_ += std::clamp(rowsPerSweep_, 0.1, 4.0);
        if (radio_) {
            rangeDb_ = radio_->sweepRangeDb();
        }
        if (autoLevels_) {
            // Colour tracking: floor and ceiling follow the 10 % and 99 % quantile
            // sluggishly (12 % per frame). The floor lies 2 dB below the quiet
            // level, the ceiling at least 25 dB above the floor: the noise keeps
            // its gradations in the lower part of the colour map instead of
            // spreading over all of it, signals become bright.
            const double perDb = double(kMaxLevel) / std::max(rangeDb_, 1.0);
            const double quiet = quantile(points, 0.10) - kAdaptBelowDb * perDb;
            const double loud = quantile(points, 0.99);
            wfFloor_ += (quiet - wfFloor_) * kAdaptRate;
            wfCeiling_ += (std::max(loud, wfFloor_ + kAdaptMinSpanDb * perDb) - wfCeiling_) * kAdaptRate;
        } else {
            // Fixed: the colour map spans exactly ref. level and range, as the spectrum.
            wfFloor_ = 0.0;
            wfCeiling_ = double(kMaxLevel);
        }
        if (rowCredit_ >= 1.0 - 1e-9) {
            QByteArray row(width, '\0');
            const double span = std::max(wfCeiling_ - wfFloor_, 1.0);
            for (int i = 0; i < width; ++i) {
                const double level = double(rowSum_[std::size_t(i)]) / double(rowSweeps_);
                const double t = std::clamp((level - wfFloor_) / span, 0.0, 1.0);
                row[i] = char(std::lround(t * kMaxLevel)); // already the colour level
            }
            while (rowCredit_ >= 1.0 - 1e-9) {
                pushRow(row);
                rowCredit_ -= 1.0;
            }
            std::fill(rowSum_.begin(), rowSum_.end(), 0);
            rowSweeps_ = 0;
        }
    }
    last_ = points;
    // Per time, not per pass: at a higher sample rate the passes come more often.
    smoothSpectrum(curve_, points, smoothingFor(smoothing_, radio_ ? radio_->sweepFrameSeconds() : 0.0));
    updateHold(points);
    if (radio_) {
        peaks_ = radio_->sweepPeaks();
        const double s9Before = s9BelowDb_;
        const double rangeBefore = rangeDb_;
        s9BelowDb_ = radio_->sweepS9BelowDb();
        rangeDb_ = radio_->sweepRangeDb();
        const auto same = [](double a, double b) { return a == b || (std::isnan(a) && std::isnan(b)); };
        if (!same(s9Before, s9BelowDb_) || !same(rangeBefore, rangeDb_)) {
            Q_EMIT levelsChanged();
        }
    }
    update();
}

double WaterfallItem::s9Y() const {
    if (unit_.isEmpty() || !std::isfinite(s9BelowDb_) || rangeDb_ <= 0.0 || s9BelowDb_ < 0.0 || s9BelowDb_ > rangeDb_) {
        return std::numeric_limits<double>::quiet_NaN();
    }
    // As paint() and paintLevels() place it.
    const double split = std::round(height() * spectrumFraction_);
    return split * s9BelowDb_ / rangeDb_;
}

QVariantMap WaterfallItem::s9Drag(double y, bool shift, double s9Below, double ref, double range) const {
    const double split = std::round(height() * spectrumFraction_);
    const double fraction = split > 0.0 ? y / split : 0.5;
    const ScopeScale scale = dragS9Scale(fraction, shift, s9Below, ref, range);
    return {{QStringLiteral("ref"), scale.ref}, {QStringLiteral("range"), scale.range}};
}

ScopeScale dragS9Scale(double fraction, bool shift, double s9Below, double ref, double range) {
    const double f = std::clamp(fraction, kDragEdge, 1.0 - kDragEdge);
    const auto roundTo = [](double value, double step) { return std::round(value / step) * step; };
    // The top edge lies at -10 dBFS - ref (pluto_rig.cpp): raising the top by d
    // lowers the ref. level by d.
    if (shift) {
        // Range stays, the S9 line goes to f: the top edge moves by f * range - s9Below.
        const double newRef = roundTo(ref - (f * range - s9Below), kRefStep);
        return {std::clamp(newRef, kRefMin, kRefMax), range};
    }
    // Spreading: the bottom edge stays, S9 keeps its level and lands at f. The
    // distance S9 - bottom is range - s9Below and must fill 1 - f of the height.
    double newRange = (range - s9Below) / (1.0 - f);
    // The ref. level moves by as much as the range: keep both within their limits.
    const double low = std::max(kRangeMin, range + ref - kRefMax);
    const double high = std::min(kRangeMax, range + ref - kRefMin);
    newRange = roundTo(std::clamp(newRange, low, high), kRangeStep);
    const double newRef = roundTo(ref - (newRange - range), kRefStep);
    return {std::clamp(newRef, kRefMin, kRefMax), newRange};
}

// Shift the history by `columns` columns; positive = the section lies higher,
// the rows move to the left. Fractions are accumulated so that even small steps
// (10 Hz at 100 Hz per column) move correctly together. Columns that become
// free are dark (level 0).
void WaterfallItem::shiftHistory(double columns) {
    shiftRest_ += columns;
    const int shift = int(std::lround(shiftRest_));
    if (shift == 0 || levelsWidth_ <= 0) {
        return;
    }
    shiftRest_ -= double(shift);
    const int width = levelsWidth_;
    const int moved = std::abs(shift);
    auto shiftLine = [&](auto* line) {
        using T = std::remove_pointer_t<decltype(line)>;
        if (moved >= width) {
            std::fill(line, line + width, T{});
        } else if (shift > 0) {
            std::copy(line + moved, line + width, line);
            std::fill(line + width - moved, line + width, T{});
        } else {
            std::copy_backward(line, line + width - moved, line + width);
            std::fill(line, line + moved, T{});
        }
    };
    auto* levels = reinterpret_cast<unsigned char*>(levels_.data());
    for (int row = 0; row < kHistoryRows; ++row) {
        shiftLine(levels + qsizetype(row) * width);
    }
    if (rowSum_.size() == std::size_t(width)) {
        shiftLine(rowSum_.data());
    }
    redrawHistory(); // from the shifted rows on the next paint
}

int WaterfallItem::historyLevel(int age, int column) const {
    if (levelsWidth_ <= 0 || age < 0 || age >= std::min(rows_, kHistoryRows) || column < 0 || column >= levelsWidth_) {
        return -1;
    }
    const int row = (newestRow_ + age) % kHistoryRows;
    return static_cast<unsigned char>(levels_[qsizetype(row) * levelsWidth_ + column]);
}

void WaterfallItem::pushRow(const QByteArray& points) {
    const int width = int(points.size());
    newestRow_ = (newestRow_ + kHistoryRows - 1) % kHistoryRows;
    std::memcpy(levels_.data() + qsizetype(newestRow_) * width, points.constData(), std::size_t(width));
    if (!rowDrawn_.empty()) {
        rowDrawn_[std::size_t(newestRow_)] = 0;
    }
    ++rows_;
    Q_EMIT rowsChanged();
}

double WaterfallItem::hzAt(double x) const {
    if (!(highHz_ > lowHz_) || width() <= 0) {
        return 0.0;
    }
    return lowHz_ + std::clamp(x / width(), 0.0, 1.0) * (highHz_ - lowHz_);
}

double WaterfallItem::xOf(double hz) const {
    if (!(highHz_ > lowHz_)) {
        return -1.0;
    }
    return (hz - lowHz_) / (highHz_ - lowHz_) * width();
}

int WaterfallItem::levelAt(double x) const {
    if (last_.isEmpty() || width() <= 0) {
        return -1;
    }
    const int column = std::clamp(int(x / width() * last_.size()), 0, int(last_.size()) - 1);
    return static_cast<unsigned char>(last_[column]);
}

void WaterfallItem::paint(QPainter* painter) {
    const QRectF all(0, 0, width(), height());
    const double split = std::round(height() * spectrumFraction_);
    const QRectF top(0, 0, width(), split);
    const QRectF bottom(0, split, width(), height() - split);
    paintSpectrum(painter, top);
    paintHold(painter, top);
    paintWaterfall(painter, bottom);
    paintMarkers(painter, all);
    paintScale(painter, top);
    paintLevels(painter, top);
    paintPeaks(painter, top);
}

namespace {

// Like LogRunner's scopeScale.js: S9 above 30 MHz per IARU R.1 (QO-100
// transmits down on 10.5 GHz), dBuV at 50 ohms, six dB per S unit.
constexpr double kS9Dbm = -93.0;
constexpr double kDbmToDbuv = 107.0;
constexpr double kSUnitDb = 6.0;

struct LevelLine {
    double belowDb; // dB below the top edge
    QString text;
    bool anchor; // the S9 line on which everything hangs
};

std::vector<LevelLine> absoluteLines(const QString& unit, double s9Below, double spanDb) {
    std::vector<LevelLine> lines;
    const auto add = [&](double d, const QString& text, bool anchor = false) {
        if (d >= 0.0 && d <= spanDb) {
            lines.push_back({d, text, anchor});
        }
    };
    if (unit == QStringLiteral("s")) {
        add(s9Below, QStringLiteral("S9"), true);
        for (int s = 8; s >= 1; --s) {
            add(s9Below + (9 - s) * kSUnitDb, QStringLiteral("S%1").arg(s));
        }
        // Above S9, radio counts on in steps of ten, not in S units.
        for (int plus = 10; plus <= 60; plus += 10) {
            add(s9Below - plus, QStringLiteral("+%1").arg(plus));
        }
        return lines;
    }
    if (unit != QStringLiteral("dbm") && unit != QStringLiteral("dbuv")) {
        return lines;
    }
    const double offset = unit == QStringLiteral("dbuv") ? kDbmToDbuv : 0.0;
    const double top = kS9Dbm + offset + s9Below;
    const double bottom = top - spanDb;
    for (double value = std::ceil(bottom / 10.0) * 10.0; value <= top; value += 10.0) {
        add(top - value, QString::number(int(value)));
    }
    add(s9Below, QString::number(int(std::lround(kS9Dbm + offset))), true);
    return lines;
}

QString peakText(int mode, double hz, double belowDb, double s9Below) {
    if (mode == 0) {
        return {};
    }
    if (mode != 1 && mode != 2 && mode != 3) {
        return QLocale().toString(hz / 1e6, 'f', 3); // numbers in the chosen language
    }
    if (!std::isfinite(s9Below)) {
        return QStringLiteral("-%1 dB").arg(std::lround(belowDb));
    }
    const double overS9 = s9Below - belowDb;
    if (mode == 2) {
        return QStringLiteral("%1 dBm").arg(std::lround(kS9Dbm + overS9));
    }
    if (mode == 3) {
        return QStringLiteral("%1 dBµV").arg(std::lround(kS9Dbm + overS9 + kDbmToDbuv));
    }
    if (overS9 >= 0.5) {
        return QStringLiteral("S9+%1").arg(std::lround(overS9));
    }
    return QStringLiteral("S%1").arg(std::clamp(std::lround(9.0 + overS9 / kSUnitDb), 0L, 9L));
}

} // namespace

void WaterfallItem::paintLevels(QPainter* painter, const QRectF& area) {
    if (unit_.isEmpty() || !std::isfinite(s9BelowDb_) || rangeDb_ <= 0.0) {
        return;
    }
    QFont font = painter->font();
    font.setPixelSize(10);
    painter->setFont(font);
    // If the spectrum is low, the labels would otherwise overlap:
    // S9 always, the others only with one line height of spacing.
    constexpr double kLabelGap = 11.0;
    std::vector<LevelLine> lines = absoluteLines(unit_, s9BelowDb_, rangeDb_);
    std::stable_sort(lines.begin(), lines.end(),
                     [](const LevelLine& a, const LevelLine& b) { return a.anchor > b.anchor; });
    std::vector<double> labelled;
    for (const LevelLine& line : lines) {
        const double y = area.top() + area.height() * line.belowDb / rangeDb_;
        // The frequency axis is at the top; no level labels there.
        constexpr double kAxisHeight = 16.0;
        if (y < area.top() + kAxisHeight && !line.anchor) {
            continue;
        }
        const bool room = std::none_of(labelled.begin(), labelled.end(),
                                       [y](double other) { return std::abs(other - y) < kLabelGap; });
        if (!room) {
            continue;
        }
        labelled.push_back(y);
        levelLine(painter, y, area.left() + 30, area.right(),
                  line.anchor ? QColor(255, 200, 87, 150) : QColor(255, 255, 255, 40));
        painter->setPen(line.anchor ? QColor(255, 200, 87) : QColor(170, 180, 200));
        painter->drawText(QRectF(area.left() + 2, y - 7, 28, 14), Qt::AlignLeft | Qt::AlignVCenter, line.text);
    }
}

void WaterfallItem::paintPeaks(QPainter* painter, const QRectF& area) {
    if (peaks_.isEmpty() || last_.isEmpty() || !(highHz_ > lowHz_)) {
        return;
    }
    const int n = int(last_.size());
    QFont font = painter->font();
    font.setPixelSize(10);
    painter->setFont(font);
    std::vector<QRectF> taken; // close together: only the first label, the marker stays
    for (int column : peaks_) {
        if (column < 0 || column >= n) {
            continue;
        }
        const int level = std::min(int(static_cast<unsigned char>(last_[column])), kMaxLevel);
        const double x = area.left() + area.width() * (column + 0.5) / n;
        const double y = area.bottom() - area.height() * level / double(kMaxLevel);
        QPainterPath mark;
        mark.moveTo(x, y - 2);
        mark.lineTo(x - 4, y - 9);
        mark.lineTo(x + 4, y - 9);
        mark.closeSubpath();
        painter->fillPath(mark, QColor(255, 200, 87));
        const double hz = lowHz_ + (highHz_ - lowHz_) * (column + 0.5) / n;
        const double belowDb = (kMaxLevel - level) / double(kMaxLevel) * rangeDb_;
        const QString text = peakText(peakLabel_, hz, belowDb, s9BelowDb_);
        if (!text.isEmpty()) {
            const double textWidth = painter->fontMetrics().horizontalAdvance(text) + 4.0;
            const QRectF box(x - textWidth / 2, std::max(area.top(), y - 23), textWidth, 12);
            if (std::none_of(taken.begin(), taken.end(),
                             [&box](const QRectF& other) { return other.intersects(box); })) {
                taken.push_back(box);
                painter->setPen(QColor(255, 220, 140));
                painter->drawText(box, Qt::AlignHCenter | Qt::AlignVCenter, text);
            }
        }
    }
}

void WaterfallItem::paintSpectrum(QPainter* painter, const QRectF& area) {
    // Grid like PlutoTRX: every 6 dB (one S unit), curve colour with 10 %
    // opacity; below 6 px spacing every second line.
    if (rangeDb_ > 0.0) {
        double stepDb = kSUnitStepDb;
        while (area.height() * stepDb / rangeDb_ < 6.0) {
            stepDb *= 2.0;
        }
        QColor grid = curveColor_;
        grid.setAlphaF(0.10f);
        for (double db = stepDb; db < rangeDb_; db += stepDb) {
            const double y = std::round(area.top() + area.height() * db / rangeDb_) + 0.5;
            levelLine(painter, y, area.left(), area.right(), grid);
        }
    }
    if (curve_.empty()) {
        return;
    }
    // Per pixel the peak of the columns beneath it, so that narrow carriers
    // do not vanish between the pixels. The smoothed curve is drawn.
    const int pixels = std::max(1, int(area.width()));
    const int n = int(curve_.size());
    QPolygonF line(pixels);
    QVector<QLineF> fill(pixels);
    for (int px = 0; px < pixels; ++px) {
        const int from = int(std::floor(double(px) * n / pixels));
        const int to = std::max(from + 1, int(std::floor(double(px + 1) * n / pixels)));
        float level = 0.0F;
        for (int i = from; i < std::min(to, n); ++i) {
            level = std::max(level, curve_[std::size_t(i)]);
        }
        const double x = area.left() + px + 0.5;
        const double y = area.bottom() - area.height() * std::min(double(level), double(kMaxLevel)) / double(kMaxLevel);
        line[px] = QPointF(x, y);
        fill[px] = QLineF(x, y, x, area.bottom());
    }
    // Real noise turns the curve into a heavily jagged polygon. Filling that
    // with smoothing cost 31 ms per frame on the Pi (2.6 ms on the smooth test
    // signal). The area is therefore made of vertical strokes without smoothing,
    // the curve a simple line.
    // Area like PlutoTRX (after SDR Console): a gradient that starts at the noise
    // floor (median of the curve, 6 px above it) with 70 % opacity and fades to
    // 22 % towards the bottom edge.
    std::vector<double> ys(std::size_t(line.size()));
    for (int i = 0; i < line.size(); ++i) {
        ys[std::size_t(i)] = line[i].y();
    }
    std::nth_element(ys.begin(), ys.begin() + std::ptrdiff_t(ys.size() / 2), ys.end());
    const double floorY = std::clamp(ys[ys.size() / 2] - 6.0, area.top(), area.bottom());
    QLinearGradient shade(QPointF(0, floorY), QPointF(0, area.bottom()));
    QColor strong = curveColor_;
    strong.setAlphaF(0.70f);
    QColor weak = curveColor_;
    weak.setAlphaF(0.22f);
    shade.setColorAt(0.0, strong);
    shade.setColorAt(1.0, weak);
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, false);
    paintCurveFill(painter, fill, shade, curveColor_, curveFill_);
    painter->setPen(QPen(curveColor_, 1.0));
    painter->drawPolyline(line);
    painter->restore();
}

// The image at window width, without content, and which columns lie beneath each
// pixel. Only does something when one of the two widths has changed.
void WaterfallItem::fitHistory(int pixels) {
    if (history_.width() == pixels && pixelsFor_ == levelsWidth_) {
        return;
    }
    if (history_.width() != pixels) {
        history_ = QImage(pixels, kHistoryRows, QImage::Format_RGB32);
    }
    pixelsFor_ = levelsWidth_;
    pixelFrom_.resize(std::size_t(pixels));
    pixelTo_.resize(std::size_t(pixels));
    for (int px = 0; px < pixels; ++px) {
        const int from = int(qint64(px) * levelsWidth_ / pixels);
        pixelFrom_[std::size_t(px)] = from;
        pixelTo_[std::size_t(px)] = std::min(levelsWidth_,
                                             std::max(from + 1, int(qint64(px + 1) * levelsWidth_ / pixels)));
    }
    rowDrawn_.assign(std::size_t(kHistoryRows), 0);
}

// The levels or the colours have changed: every row is drawn again once it is shown.
void WaterfallItem::redrawHistory() {
    std::fill(rowDrawn_.begin(), rowDrawn_.end(), char(0));
}

// One row of the ring at window width. Like PlutoTRX (canvas at data
// resolution, stretched smoothly by the browser): per pixel the average of the
// columns beneath it. The columns themselves already take the peak at a signal
// (service: average in noise, maximum at a signal), so narrow carriers stay visible.
void WaterfallItem::renderRow(int row) {
    const int pixels = history_.width();
    const auto* levels = reinterpret_cast<const unsigned char*>(levels_.constData()) + qsizetype(row) * levelsWidth_;
    auto* line = reinterpret_cast<QRgb*>(history_.scanLine(row));
    for (int px = 0; px < pixels; ++px) {
        const int from = pixelFrom_[std::size_t(px)];
        const int to = pixelTo_[std::size_t(px)];
        int level = int(levels[from]);
        if (to - from > 1) {
            for (int i = from + 1; i < to; ++i) {
                level += int(levels[i]);
            }
            level = (level + (to - from) / 2) / (to - from);
        }
        line[px] = palette_[std::size_t(std::min(level, kMaxLevel))];
    }
}

void WaterfallItem::paintWaterfall(QPainter* painter, const QRectF& area) {
    if (levelsWidth_ <= 0 || area.height() <= 0) {
        return;
    }
    // The image has the width of the window; if that changes, it is rebuilt from
    // the levels.
    const int pixels = std::max(
        1, int(std::lround(area.width() * (window() != nullptr ? window()->effectiveDevicePixelRatio() : 1.0))));
    fitHistory(pixels);
    // One row per pixel: the height in device pixels says how many of the newest
    // rows are visible. Newest on top: first from newestRow_ to the end of the
    // ring, then from the start.
    const double ratio = window() != nullptr ? window()->effectiveDevicePixelRatio() : 1.0;
    const int wanted = std::max(1, int(std::lround(area.height() * ratio)));
    const int shown = std::min(wanted, kHistoryRows);
    shownRows_ = shown;
    for (int age = 0; age < shown; ++age) {
        const int row = (newestRow_ + age) % kHistoryRows;
        if (rowDrawn_[std::size_t(row)] == 0) {
            renderRow(row);
            rowDrawn_[std::size_t(row)] = 1;
        }
    }
    const double rowHeight = area.height() / wanted;
    const int firstPart = std::min(shown, kHistoryRows - newestRow_);
    const int secondPart = shown - firstPart;
    painter->setRenderHint(QPainter::SmoothPixmapTransform, false);
    painter->drawImage(QRectF(area.left(), area.top(), area.width(), firstPart * rowHeight), history_,
                       QRectF(0, newestRow_, history_.width(), firstPart));
    if (secondPart > 0) {
        painter->drawImage(
            QRectF(area.left(), area.top() + firstPart * rowHeight, area.width(), secondPart * rowHeight), history_,
            QRectF(0, 0, history_.width(), secondPart));
    }
}

void WaterfallItem::paintMarkers(QPainter* painter, const QRectF& area) {
    if (!(highHz_ > lowHz_) || vfoHz_ <= 0.0) {
        return;
    }
    const double x = xOf(vfoHz_);
    const QColor vfoColor(255, 80, 60);
    // The filter as in the Detail view (TraceItem): area 90 % transparent white
    // over spectrum and waterfall, both edges dashed in the VFO colour. Only set
    // in zoom, where it is wider than a few pixels.
    if (passHighHz_ > passLowHz_) {
        const double a = xOf(vfoHz_ + passLowHz_);
        const double b = xOf(vfoHz_ + passHighHz_);
        const double left = std::clamp(a, area.left(), area.right());
        const double right = std::clamp(b, area.left(), area.right());
        if (right > left) {
            painter->fillRect(QRectF(QPointF(left, area.top()), QPointF(right, area.bottom())),
                              QColor(255, 255, 255, 26));
        }
        QPen edgePen(vfoColor, 1.0);
        edgePen.setStyle(Qt::DashLine);
        painter->setPen(edgePen);
        for (const double edge : {a, b}) {
            if (edge >= area.left() && edge <= area.right()) {
                painter->drawLine(QPointF(edge, area.top()), QPointF(edge, area.bottom()));
            }
        }
    }
    if (x >= area.left() && x <= area.right()) {
        uprightLine(painter, x, area, vfoColor);
        // The line carries the letter of the active VFO, as in LogRunner:
        // this shows the A/B switch and, in split, which line is receive.
        if (!vfoName_.isEmpty()) {
            paintMarkerLabel(painter, area, x, vfoName_);
        }
    } else {
        // In zoom, the VFO may run out of the visible section: an arrow at the edge
        // shows on which side it lies.
        paintMarkerLabel(painter, area, x, vfoName_, x < area.left() ? -1 : 1);
    }
    // The transmitting VFO in split: same colour, dashed, "B TX".
    if (splitHz_ > 0.0) {
        const double sx = xOf(splitHz_);
        if (sx >= area.left() && sx <= area.right()) {
            QPen dashed(vfoColor, 1.0);
            dashed.setStyle(Qt::DashLine);
            painter->setPen(dashed);
            painter->drawLine(QPointF(sx, area.top()), QPointF(sx, area.bottom()));
            paintMarkerLabel(painter, area, sx, splitName_ + QStringLiteral(" TX"));
        }
    }
}

// A label at the top of a line, on a semi-transparent background; near the
// right edge it sits to the left of the line.
void WaterfallItem::paintMarkerLabel(QPainter* painter, const QRectF& area, double x, const QString& text, int arrow) {
    QFont font = painter->font();
    font.setPixelSize(10);
    font.setBold(true);
    painter->setFont(font);
    // With arrow: 10 px more room (triangle 6 wide, 8 high, 2 margin).
    const double textW = text.isEmpty() ? 0.0 : painter->fontMetrics().horizontalAdvance(text) + 4.0;
    const double w = textW + (arrow != 0 ? 10.0 : 0.0);
    const double h = 12.0;
    const bool left = x > area.left() + area.width() * 0.9;
    const double boxX = arrow < 0   ? area.left() + 1.0
                        : arrow > 0 ? area.right() - w - 1.0
                        : left      ? x - w - 1.0
                                    : x + 1.0;
    const QRectF box(boxX, area.top() + 14.0, w, h);
    const QColor color(255, 80, 60);
    painter->fillRect(box, QColor(4, 6, 18, 180));
    QRectF textBox = box;
    if (arrow != 0) {
        const double tip = arrow < 0 ? box.left() + 2.0 : box.right() - 2.0;
        const double base = arrow < 0 ? tip + 6.0 : tip - 6.0;
        const double mid = box.center().y();
        QPainterPath mark;
        mark.moveTo(tip, mid);
        mark.lineTo(base, mid - 4.0);
        mark.lineTo(base, mid + 4.0);
        mark.closeSubpath();
        painter->fillPath(mark, color);
        textBox = arrow < 0 ? box.adjusted(10.0, 0.0, 0.0, 0.0) : box.adjusted(0.0, 0.0, -10.0, 0.0);
    }
    painter->setPen(color);
    painter->drawText(textBox, Qt::AlignCenter, text);
}

void WaterfallItem::paintScale(QPainter* painter, const QRectF& area) {
    if (!(highHz_ > lowHz_)) {
        return;
    }
    const double span = highHz_ - lowHz_;
    const double step = niceStep(span, std::max(2, int(area.width() / 110)));
    QFont font = painter->font();
    font.setPixelSize(11);
    painter->setFont(font);
    const int decimals = step >= 1000.0 ? 0 : (step >= 100.0 ? 1 : 2);
    for (double hz = std::ceil(lowHz_ / step) * step; hz <= highHz_; hz += step) {
        const double x = xOf(hz);
        uprightLine(painter, x, area, QColor(60, 75, 100));
        // As kHz with the last digits - the megahertz are shown in the display.
        const double khz = std::fmod(hz, 1e6) / 1000.0;
        painter->setPen(QColor(170, 185, 210));
        painter->drawText(QPointF(x + 3, area.top() + 12), QLocale().toString(khz, 'f', decimals));
    }
}

void WaterfallItem::setHoldMs(int ms) {
    ms = ms < 0 ? -1 : ms;
    if (ms != holdMs_) {
        holdMs_ = ms;
        clearHold();
        Q_EMIT holdChanged();
    }
}

void WaterfallItem::setHoldSmoothed(bool smoothed) {
    if (smoothed != holdSmoothed_) {
        holdSmoothed_ = smoothed;
        clearHold();
        Q_EMIT holdChanged();
    }
}

void WaterfallItem::setHoldScale(const QString& scale) {
    if (scale != holdScale_) {
        holdScale_ = scale;
        clearHold();
        Q_EMIT holdChanged();
    }
}

void WaterfallItem::clearHold() {
    hold_.clear();
    holdSince_.clear();
    update();
}

// Per column: a higher value replaces the held one immediately and restarts the
// time; once the hold time is over, the current level applies. By default from
// the unsmoothed frames, otherwise smoothing would remove exactly the short
// peaks that Max Hold is meant to show; with holdSmoothed from the curve.
void WaterfallItem::updateHold(const QByteArray& points) {
    if (holdMs_ == 0) {
        hold_.clear();
        holdSince_.clear();
        return;
    }
    const std::size_t n = std::size_t(points.size());
    const qint64 now = clock_.elapsed();
    if (hold_.size() != n) {
        hold_.assign(n, 0);
        holdSince_.assign(n, now);
    }
    for (std::size_t i = 0; i < n; ++i) {
        const auto level = holdSmoothed_ && curve_.size() == n
                               ? static_cast<unsigned char>(std::clamp(std::lround(curve_[i]), 0L, 255L))
                               : static_cast<unsigned char>(points[qsizetype(i)]);
        if (level >= hold_[i] || (holdMs_ > 0 && now - holdSince_[i] >= holdMs_)) {
            hold_[i] = level;
            holdSince_[i] = now;
        }
    }
}

int WaterfallItem::holdLevelAt(double x) const {
    if (hold_.empty() || width() <= 0) {
        return -1;
    }
    const int n = int(hold_.size());
    const int i = std::clamp(int(std::floor(x / width() * n)), 0, n - 1);
    return hold_[std::size_t(i)];
}

// The held line: thin, without fill, above the curve (token scopeHold).
// Per pixel the peak of the columns beneath it, as with the curve.
void WaterfallItem::paintHold(QPainter* painter, const QRectF& area) {
    if (hold_.empty()) {
        return;
    }
    const int pixels = std::max(1, int(area.width()));
    const int n = int(hold_.size());
    QPolygonF line(pixels);
    for (int px = 0; px < pixels; ++px) {
        const int from = int(std::floor(double(px) * n / pixels));
        const int to = std::max(from + 1, int(std::floor(double(px + 1) * n / pixels)));
        int level = 0;
        for (int i = from; i < std::min(to, n); ++i) {
            level = std::max(level, int(hold_[std::size_t(i)]));
        }
        const double y = area.bottom() - area.height() * std::min(level, kMaxLevel) / double(kMaxLevel);
        line[px] = QPointF(area.left() + px + 0.5, y);
    }
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, false);
    painter->setPen(QPen(QColor(255, 255, 255, 153), 1.0));
    painter->drawPolyline(line);
    painter->restore();
}

} // namespace styxmtr::app
