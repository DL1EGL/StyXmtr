#include "app/trace_item.h"
#include "app/scope_colors.h"
#include "app/scope_schemes.h"
#include "app/spectrum_smoothing.h"

#include <QLocale>
#include <QPainter>
#include <QPainterPath>
#include <QQuickWindow>

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace styxmtr::app {

namespace {

// Reserve of rows. One row is drawn per pixel of the height, as with the large
// waterfall. Detail and beacon are smaller; 1200 is enough even for tall windows.
constexpr int kHistoryRows = 1200;

} // namespace

int TraceItem::historyRows() {
    return kHistoryRows;
}

TraceItem::TraceItem(QQuickItem* parent) : QQuickPaintedItem(parent) {
    setAntialiasing(true);
    setOpaquePainting(true);
    setFillColor(QColor(10, 12, 20));
    connect(this, &TraceItem::styleChanged, this, [this] { update(); });
    // An own scheme was saved or deleted, or the preview changed: take the new colours.
    const auto follow = [this] {
        if (ScopeSchemes::followsSchemes(colors_)) {
            recolor();
        }
    };
    connect(ScopeSchemes::instance(), &ScopeSchemes::changed, this, follow);
    connect(ScopeSchemes::instance(), &ScopeSchemes::previewChanged, this, follow);
    buildPalette();
}

// 256 colours per scheme; the ring remembers the level per pixel, so that
// another scheme also recolours the old rows.
void TraceItem::buildPalette() {
    const ScopePalette scheme = ScopeSchemes::instance()->palette(colors_);
    for (int i = 0; i < 256; ++i) {
        palette_[std::size_t(i)] = paletteAt(scheme, double(i) / 255.0);
    }
    curveColor_ = scheme.curve;
    curveFill_ = scheme.fill;
}

void TraceItem::setColors(const QString& colors) {
    if (colors == colors_) {
        return;
    }
    colors_ = colors;
    recolor();
}

void TraceItem::setAutoLevels(bool on) {
    if (on == autoLevels_) {
        return;
    }
    autoLevels_ = on;
    adaptFresh_ = true; // back to Auto: settle at once on the next frame
    Q_EMIT styleChanged();
}

int TraceItem::historyStage(int age, int column) const {
    const int width = history_.width();
    if (age < 0 || age >= rows_ || column < 0 || column >= width ||
        stages_.size() != std::size_t(width) * kHistoryRows) {
        return -1;
    }
    const int row = (next_ + age) % kHistoryRows;
    return stages_[std::size_t(row) * std::size_t(width) + std::size_t(column)];
}

void TraceItem::recolor() {
    buildPalette();
    if (!history_.isNull() && stages_.size() == std::size_t(history_.width()) * kHistoryRows) {
        for (int y = 0; y < kHistoryRows; ++y) {
            auto* row = reinterpret_cast<QRgb*>(history_.scanLine(y));
            const unsigned char* stage = stages_.data() + std::size_t(y) * std::size_t(history_.width());
            for (int x = 0; x < history_.width(); ++x) {
                row[x] = palette_[stage[x]];
            }
        }
    }
    Q_EMIT styleChanged();
}

double TraceItem::fractionOf(double level) const {
    if (dbStep_ > 0.0) {
        const double db = dbBase_ + level * dbStep_;
        return std::clamp((db - bottomDb_) / std::max(rangeDb_, 1.0), 0.0, 1.0);
    }
    return std::clamp(level / std::max(maxLevel_, 1.0), 0.0, 1.0);
}

double TraceItem::shiftOf(double hz) const {
    return anchorHz_ > 0.0 && hz > 0.0 && widthHz_ > 0.0 ? (hz - anchorHz_) / widthHz_ : 0.0;
}

void TraceItem::setPoints(const QByteArray& points) {
    if (points == points_) {
        return;
    }
    points_ = points;
    pointsDirty_ = true;
    schedule();
}

void TraceItem::setFrame(double frame) {
    if (frame == frame_) {
        return;
    }
    frame_ = frame;
    schedule();
}

// Only evaluate once all values of this frame are present: QML sets points,
// frame number, noise floor and scale in any order. If the row were coloured
// immediately, the fallback scale would still apply to the first frame after
// switching on, and a red row would run through the waterfall.
// The row comes in the polish right before the next frame, together with the
// bindings of the same poll: one frame per poll instead of two (measured on the
// Pi 5, 19 Dec 2026: 21 instead of 29 frames/s, about 4 points of a core less).
// Without a shown window there is no frame: then the event loop commits it, so
// the waterfall of a hidden window keeps running.
void TraceItem::schedule() {
    if (points_.isEmpty()) {
        return;
    }
    const QQuickWindow* shown = window();
    if (shown != nullptr && shown->isExposed()) {
        if (!rowPending_) {
            rowPending_ = true;
            polish();
        }
        return;
    }
    if (!queuedPending_) {
        queuedPending_ = true;
        QMetaObject::invokeMethod(
            this,
            [this] {
                queuedPending_ = false;
                commitRow();
            },
            Qt::QueuedConnection);
    }
}

void TraceItem::updatePolish() {
    if (rowPending_) {
        commitRow();
    }
}

void TraceItem::commitRow() {
    rowPending_ = false;
    if (points_.isEmpty()) {
        return;
    }
    // A frame with a new number is new; without a number, one with new values.
    // The same frame again (polling is faster than new frames arrive):
    // no second row, no new drawing.
    const bool fresh = frame_ >= 0.0 ? frame_ != lastFrame_ : pointsDirty_;
    pointsDirty_ = false;
    lastFrame_ = frame_;
    if (!fresh) {
        return;
    }
    if (smoothKey_ != curveKey_ || (anchorHz_ > 0.0 && centerHz_ != curveHz_)) {
        curve_.clear();
        curveKey_ = smoothKey_;
    }
    curveHz_ = centerHz_;
    smoothSpectrum(curve_, points_, smoothing_);
    const int width = int(points_.size());
    if (history_.width() != width) {
        history_ = QImage(width, kHistoryRows, QImage::Format_RGB32);
        history_.fill(palette_[0]);
        stages_.assign(std::size_t(width) * kHistoryRows, 0);
        rowHz_.assign(kHistoryRows, 0.0);
        next_ = 0;
        rows_ = 0;
    }
    // Backwards into the ring: from next_ to the end the rows then run from new
    // to old, and two image draw calls paint the whole waterfall.
    next_ = (next_ + kHistoryRows - 1) % kHistoryRows;
    rowHz_[std::size_t(next_)] = centerHz_;
    auto* row = reinterpret_cast<QRgb*>(history_.scanLine(next_));
    std::vector<double> stages = std::vector<double>(static_cast<std::size_t>(width));
    for (int i = 0; i < width; ++i) {
        stages[std::size_t(i)] = fractionOf(static_cast<unsigned char>(points_[i]));
    }
    if (adaptRate_ > 0.0 && autoLevels_) {
        // Colour tracking: floor and ceiling follow the 10 % and 99 % quantile,
        // the first frame directly. On a dB scale the floor lies 2 dB below the
        // quiet level and the ceiling at least 25 dB above the floor, so the noise
        // keeps its gradations in the lower part of the colour map. Without a dB
        // scale the minimum span is 12 of 160 levels, as in PlutoTRX.
        std::vector<double> sorted = stages;
        const auto at = [&sorted](double q) {
            const auto k = std::size_t(q * double(sorted.size() - 1));
            std::nth_element(sorted.begin(), sorted.begin() + std::ptrdiff_t(k), sorted.end());
            return sorted[k];
        };
        const double perDb = dbStep_ > 0.0 ? 1.0 / std::max(rangeDb_, 1.0) : 0.0;
        const double minSpan = dbStep_ > 0.0 ? 25.0 * perDb : 12.0 / 160.0;
        const double quiet = at(0.10) - 2.0 * perDb;
        const double loud = at(0.99);
        const double rate = adaptFresh_ ? 1.0 : adaptRate_;
        adaptFresh_ = false;
        adaptFloor_ += (quiet - adaptFloor_) * rate;
        adaptCeiling_ += (std::max(loud, adaptFloor_ + minSpan) - adaptCeiling_) * rate;
        const double span = std::max(adaptCeiling_ - adaptFloor_, 1e-6);
        for (double& s : stages) {
            s = std::clamp((s - adaptFloor_) / span, 0.0, 1.0);
        }
    }
    unsigned char* kept = stages_.data() + std::size_t(next_) * std::size_t(width);
    for (int i = 0; i < width; ++i) {
        const auto stage = static_cast<unsigned char>(
            std::lround(std::clamp(stages[std::size_t(i)], 0.0, 1.0) * 255.0));
        kept[i] = stage;
        row[i] = palette_[stage];
    }
    rows_ = std::min(rows_ + 1, kHistoryRows);
    Q_EMIT pointsChanged();
    update();
}

void TraceItem::clear() {
    points_.clear();
    curve_.clear();
    history_ = QImage();
    stages_.clear();
    next_ = 0;
    rows_ = 0;
    adaptFresh_ = true;
    Q_EMIT pointsChanged();
    update();
}

void TraceItem::paint(QPainter* painter) {
    const QRectF all = boundingRect();
    painter->fillRect(all, QColor(6, 10, 26));
    if (view_ == QStringLiteral("spectrogram")) {
        paintSpectrogram(painter, all, std::clamp(viewFrom_, 0.0, 1.0),
                         std::clamp(viewTo_, std::clamp(viewFrom_, 0.0, 1.0) + 1e-3, 1.0));
        return;
    }
    const bool spectrum = view_ != QStringLiteral("waterfall");
    const bool waterfall = view_ != QStringLiteral("spectrum");
    const double splitAt = spectrum && waterfall ? std::clamp(split_, 0.15, 0.85) : (spectrum ? 1.0 : 0.0);
    const QRectF top(all.left(), all.top(), all.width(), all.height() * splitAt);
    const QRectF bottom(all.left(), top.bottom(), all.width(), all.height() - top.height());
    const double from = std::clamp(viewFrom_, 0.0, 1.0);
    const double to = std::clamp(viewTo_, from + 1e-3, 1.0);

    if (waterfall && !history_.isNull() && rows_ > 0) {
        // One row per pixel of the height; newest on top: first from next_ to
        // the end of the ring, then from the start.
        const double ratio = window() != nullptr ? window()->effectiveDevicePixelRatio() : 1.0;
        const int wanted = std::max(1, int(std::lround(bottom.height() * ratio)));
        const int shown = std::min(wanted, kHistoryRows);
        shownRows_ = shown;
        const double rowHeight = bottom.height() / wanted;
        const int first = std::min(shown, kHistoryRows - next_);
        const int second = shown - first;
        const double srcX = from * history_.width();
        const double srcW = (to - from) * history_.width();
        if (anchorHz_ > 0.0) {
            // Rows of the same centre in one go, each block at its own place.
            painter->save();
            painter->setClipRect(bottom);
            const double full = bottom.width() / (to - from);
            for (int age = 0; age < shown;) {
                const int row = (next_ + age) % kHistoryRows;
                const double hz = rowHz_[std::size_t(row)];
                int count = 1;
                while (age + count < shown && row + count < kHistoryRows && rowHz_[std::size_t(row + count)] == hz) {
                    ++count;
                }
                painter->drawImage(QRectF(bottom.left() + (shiftOf(hz) - from) * full, bottom.top() + age * rowHeight,
                                          full, count * rowHeight),
                                   history_, QRectF(0, row, history_.width(), count));
                age += count;
            }
            painter->restore();
        } else {
            painter->drawImage(QRectF(bottom.left(), bottom.top(), bottom.width(), first * rowHeight), history_,
                               QRectF(srcX, next_, srcW, first));
        }
        if (second > 0 && !(anchorHz_ > 0.0)) {
            painter->drawImage(
                QRectF(bottom.left(), bottom.top() + first * rowHeight, bottom.width(), second * rowHeight), history_,
                QRectF(srcX, 0, srcW, second));
        }
    }
    if (spectrum) {
        painter->setPen(QPen(QColor(255, 255, 255, 20), 1.0));
        for (int i = 1; i < 4; ++i) {
            const double y = top.top() + top.height() * i / 4.0;
            painter->drawLine(QPointF(top.left(), y), QPointF(top.right(), y));
        }
        if (!curve_.empty()) {
            // Per pixel, the peak of the values beneath it, like the large waterfall:
            // as many support points as pixels, not as values. The curve is smoothed.
            const int total = int(curve_.size());
            const int offset = std::clamp(int(from * total), 0, total - 1);
            const int n = std::max(1, std::min(total - offset, int(std::ceil((to - from) * total))));
            const int pixels = std::max(1, int(top.width()));
            const int moved = int(std::lround(shiftOf(curveHz_) * total));
            QPolygonF line(pixels);
            QVector<QLineF> fill(pixels);
            for (int px = 0; px < pixels; ++px) {
                const int lo = offset - moved + int(double(px) * n / pixels);
                const int hi = std::max(lo + 1, offset - moved + int(double(px + 1) * n / pixels));
                float peak = 0.0F;
                for (int i = std::max(lo, 0); i < std::min({hi, offset - moved + n, total}); ++i) {
                    peak = std::max(peak, curve_[std::size_t(i)]);
                }
                const double x = top.left() + px + 0.5;
                const double y = top.bottom() - top.height() * fractionOf(peak);
                line[px] = QPointF(x, y);
                fill[px] = QLineF(x, y, x, top.bottom());
            }
            // As in the large waterfall: filling jagged noise smoothly is expensive
            // on the Pi; vertical strokes and a simple line are enough. The strokes
            // carry the gradient of PlutoTRX: 70 % at the noise floor, 22 % at the bottom.
            std::vector<double> ys(std::size_t(line.size()));
            for (int i = 0; i < line.size(); ++i) {
                ys[std::size_t(i)] = line[i].y();
            }
            std::nth_element(ys.begin(), ys.begin() + std::ptrdiff_t(ys.size() / 2), ys.end());
            const double floorY = std::clamp(ys[ys.size() / 2] - 6.0, top.top(), top.bottom());
            const QColor curveColor = curveColor_;
            QLinearGradient shade(QPointF(0, floorY), QPointF(0, top.bottom()));
            QColor strong = curveColor;
            strong.setAlphaF(0.70f);
            QColor weak = curveColor;
            weak.setAlphaF(0.22f);
            shade.setColorAt(0.0, strong);
            shade.setColorAt(1.0, weak);
            painter->save();
            painter->setRenderHint(QPainter::Antialiasing, false);
            paintCurveFill(painter, fill, shade, curveColor, curveFill_);
            painter->setPen(QPen(curveColor, 1.0));
            painter->drawPolyline(line);
            painter->restore();
        }
        if (waterfall) {
            painter->setPen(QPen(QColor(220, 225, 235), 1.0));
            painter->drawLine(QPointF(top.left(), top.bottom()), QPointF(top.right(), top.bottom()));
        }
    }
    paintGuides(painter, all, from, to);
    // The filter from start to end: white with 90 % transparency (26 of 255
    // opaque), both edges dashed in the marker colour.
    if (passFrom_ >= 0.0 && passTo_ >= 0.0 && passFrom_ != passTo_) {
        const double a = std::clamp((std::min(passFrom_, passTo_) - from) / (to - from), 0.0, 1.0);
        const double b = std::clamp((std::max(passFrom_, passTo_) - from) / (to - from), 0.0, 1.0);
        if (b > a) {
            painter->fillRect(QRectF(QPointF(all.left() + all.width() * a, all.top()),
                                     QPointF(all.left() + all.width() * b, all.bottom())),
                              QColor(255, 255, 255, 26));
        }
        QPen edgePen(markerColor_, 1.0);
        edgePen.setStyle(Qt::DashLine);
        painter->setPen(edgePen);
        for (const double edge : {passFrom_, passTo_}) {
            const double edgeAt = (edge - from) / (to - from);
            if (edgeAt >= 0.0 && edgeAt <= 1.0) {
                const double ex = all.left() + all.width() * edgeAt;
                painter->drawLine(QPointF(ex, all.top()), QPointF(ex, all.bottom()));
            }
        }
    }
    // Centre frequency as a continuous line, beneath the marker.
    const double centerAt = (0.5 - from) / (to - from);
    if (centerColor_.alpha() > 0 && centerAt >= 0.0 && centerAt <= 1.0) {
        painter->setPen(QPen(centerColor_, 1.0));
        const double cx = all.left() + all.width() * centerAt;
        painter->drawLine(QPointF(cx, all.top()), QPointF(cx, all.bottom()));
    }
    const double markerAt = (marker_ - from) / (to - from);
    if (marker_ >= 0.0 && markerAt >= 0.0 && markerAt <= 1.0) {
        QPen pen(markerColor_, 1.0);
        if (markerDashed_) {
            pen.setStyle(Qt::DashLine);
        }
        painter->setPen(pen);
        const double x = all.left() + all.width() * markerAt;
        painter->drawLine(QPointF(x, all.top()), QPointF(x, all.bottom()));
    }
}

// Per mode a strip around each edge, as wide as the signal may be off, and the edge
// itself dashed in its middle. The strips lie beneath all lines.
void TraceItem::paintGuides(QPainter* painter, const QRectF& all, double from, double to) const {
    const auto xOf = [&](double fraction) { return all.left() + all.width() * (fraction - from) / (to - from); };
    for (const bool lines : {false, true}) {
        for (const QVariant& entry : guides_) {
            const QVariantMap guide = entry.toMap();
            const QColor color = QColor(guide.value(QStringLiteral("color")).toString());
            const double reach = std::abs(guide.value(QStringLiteral("reach")).toDouble());
            for (const QString& key : {QStringLiteral("low"), QStringLiteral("high")}) {
                const double edge = guide.value(key, -1.0).toDouble();
                if (lines) {
                    if (edge >= from && edge <= to) {
                        painter->setPen(QPen(color, 1.0, Qt::DashLine));
                        painter->drawLine(QPointF(xOf(edge), all.top()), QPointF(xOf(edge), all.bottom()));
                    }
                    continue;
                }
                const QRectF strip(QPointF(xOf(edge - reach), all.top()), QPointF(xOf(edge + reach), all.bottom()));
                QColor soft = color;
                soft.setAlphaF(0.20F);
                painter->fillRect(strip.intersected(all), soft);
            }
        }
    }
}

// The spectrogram is the waterfall turned by a quarter: each row of the ring
// becomes a column, the newest is on the right and moves to the left; 0 Hz at
// the bottom, spanHz at the top. One column per device pixel of the width, just
// as the waterfall draws one row per device pixel of the height.
void TraceItem::paintSpectrogram(QPainter* painter, const QRectF& all, double from, double to) {
    if (!history_.isNull() && rows_ > 0) {
        const double ratio = window() != nullptr ? window()->effectiveDevicePixelRatio() : 1.0;
        const int wanted = std::max(1, int(std::lround(all.width() * ratio)));
        const int shown = std::min(wanted, kHistoryRows);
        shownRows_ = shown;
        const double columnWidth = all.width() / shown;
        const int first = std::min(shown, kHistoryRows - next_);
        const int second = shown - first;
        const double srcX = from * history_.width();
        const double srcW = (to - from) * history_.width();
        painter->save();
        // (u, v) -> (left + v, bottom - u): u runs the frequency upwards, v the
        // time to the right; the newest column is on the left.
        painter->setTransform(QTransform(0.0, -1.0, 1.0, 0.0, all.left(), all.bottom()), true);
        painter->drawImage(QRectF(0.0, 0.0, all.height(), first * columnWidth), history_,
                           QRectF(srcX, next_, srcW, first));
        if (second > 0) {
            painter->drawImage(QRectF(0.0, first * columnWidth, all.height(), second * columnWidth), history_,
                               QRectF(srcX, 0, srcW, second));
        }
        painter->restore();
    }
    if (!(spanHz_ > 0.0) || all.height() < 1.0) {
        return;
    }
    // Scale on the inside left as in the history plot (LinePlot): line from left + 30,
    // value at left + 2; step chosen so that the values are at least 24 apart.
    double step = 0.0;
    for (const double candidate : {100.0, 200.0, 250.0, 500.0, 1000.0, 2000.0, 2500.0, 5000.0, 10000.0}) {
        if (candidate / spanHz_ * all.height() >= 24.0) {
            step = candidate;
            break;
        }
    }
    if (step <= 0.0) {
        return;
    }
    // 1k, 0.5k, 2.5k, 0.25k: as many decimal places as the step needs.
    const int digits = std::fmod(step, 1000.0) == 0.0 ? 0 : (std::fmod(step, 100.0) == 0.0 ? 1 : 2);
    QFont font = painter->font();
    font.setFamily(QStringLiteral("sans-serif"));
    font.setPixelSize(10);
    painter->setFont(font);
    const QLocale locale;
    for (double hz = step; hz < spanHz_ - 1e-6; hz += step) {
        const double y = std::round(all.bottom() - all.height() * hz / spanHz_) + 0.5;
        if (y < all.top() + 6.0) {
            break;
        }
        painter->setPen(QPen(QColor(255, 255, 255, 41), 1.0));
        painter->drawLine(QPointF(all.left() + 30.0, y), QPointF(all.right(), y));
        painter->setPen(QColor(170, 180, 200));
        painter->drawText(QPointF(all.left() + 2.0, y + 3.5),
                          locale.toString(hz / 1000.0, 'f', digits) + QLatin1Char('k'));
    }
}

WaveItem::WaveItem(QQuickItem* parent) : QQuickPaintedItem(parent) {
    setAntialiasing(true);
    setOpaquePainting(true);
    setFillColor(QColor(10, 12, 20));
    connect(this, &WaveItem::styleChanged, this, [this] { update(); });
}

void WaveItem::setWave(const QByteArray& wave) {
    if (wave == wave_) {
        return;
    }
    wave_ = wave;
    Q_EMIT waveChanged();
    update();
}

void WaveItem::paint(QPainter* painter) {
    const QRectF all = boundingRect();
    painter->fillRect(all, QColor(10, 12, 20));
    // Grid: ten divisions across, eight high, the zero line stronger.
    painter->setPen(QPen(QColor(255, 255, 255, 22), 1.0));
    for (int i = 1; i < 10; ++i) {
        const double x = all.left() + all.width() * i / 10.0;
        painter->drawLine(QPointF(x, all.top()), QPointF(x, all.bottom()));
    }
    for (int i = 1; i < 8; ++i) {
        const double y = all.top() + all.height() * i / 8.0;
        painter->drawLine(QPointF(all.left(), y), QPointF(all.right(), y));
    }
    const double middle = all.center().y();
    painter->setPen(QPen(QColor(255, 255, 255, 60), 1.0));
    painter->drawLine(QPointF(all.left(), middle), QPointF(all.right(), middle));
    const int columns = int(wave_.size() / 4);
    if (columns < 1) {
        return;
    }
    const double scale = std::max(fullScale_, 1e-6);
    const auto sample = [this](int index) {
        const auto lo = static_cast<unsigned char>(wave_[index]);
        const auto hi = static_cast<unsigned char>(wave_[index + 1]);
        return double(static_cast<std::int16_t>(std::uint16_t(lo | (hi << 8)))) / 32767.0;
    };
    const auto yOf = [&](double v) {
        return std::clamp(middle - v / scale * all.height() / 2.0, all.top(), all.bottom());
    };
    // Per column a vertical stroke from minimum to maximum: the picture of an
    // oscilloscope, even if one column combines many samples.
    // At most one stroke per pixel: the columns beneath it combined.
    const int pixels = std::max(1, std::min(columns, int(all.width())));
    QPainterPath trace;
    for (int px = 0; px < pixels; ++px) {
        const int from = int(double(px) * columns / pixels);
        const int to = std::max(from + 1, int(double(px + 1) * columns / pixels));
        double low = 1.0;
        double high = -1.0;
        for (int c = from; c < std::min(to, columns); ++c) {
            low = std::min(low, sample(4 * c));
            high = std::max(high, sample(4 * c + 2));
        }
        // Mirrored: the newest on the left, time runs to the right.
        const double x = all.right() - (pixels == 1 ? 0.0 : all.width() * px / (pixels - 1));
        const double yLow = yOf(low);
        const double yHigh = yOf(high);
        trace.moveTo(x, std::max(yLow, yHigh) + 0.5);
        trace.lineTo(x, std::min(yLow, yHigh) - 0.5);
    }
    painter->setRenderHint(QPainter::Antialiasing, false);
    painter->setPen(QPen(triggered_ ? QColor(120, 230, 160) : QColor(120, 210, 255), 1.0));
    painter->drawPath(trace);
}

} // namespace styxmtr::app
