// Drawing rules see STYLEGUIDE.md, section 5 "SDR special elements".
#include "sg_scope.h"

#include <QFontMetrics>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QQuickWindow>

#include <algorithm>
#include <cmath>

namespace {

// Colormap: five stops, linear in RGB, rounded (design/tokens.json color.waterfallStops).
QRgb colormap(double t) {
    struct Stop {
        double at;
        int r, g, b;
    };
    static const Stop stops[] = {
        {0.00, 6, 10, 26}, {0.25, 14, 46, 120}, {0.50, 26, 140, 170}, {0.75, 232, 200, 60}, {1.00, 255, 255, 235},
    };
    t = std::clamp(t, 0.0, 1.0);
    for (std::size_t i = 1; i < std::size(stops); ++i) {
        if (t <= stops[i].at) {
            const Stop& a = stops[i - 1];
            const Stop& b = stops[i];
            const double f = (t - a.at) / (b.at - a.at);
            return qRgb(int(std::lround(a.r + f * (b.r - a.r))), int(std::lround(a.g + f * (b.g - a.g))),
                        int(std::lround(a.b + f * (b.b - a.b))));
        }
    }
    return qRgb(255, 255, 235);
}

const QColor kCurve(0x78, 0xd2, 0xeb);      // scopeCurve
const QColor kBackground(0x06, 0x0a, 0x1a); // scopeBackground
const QColor kVfo(0xff, 0x50, 0x3c);        // vfoMarker
constexpr double kAdaptRate = 0.12;
constexpr double kAdaptMinSpan = 12.0;
constexpr double kSUnitDb = 6.0;
constexpr double kS9Dbm = -93.0;
constexpr double kDbmToDbuv = 107.0;

double quantile(const std::vector<unsigned char>& points, double q) {
    std::vector<unsigned char> v(points);
    if (v.empty())
        return 0.0;
    const auto k = std::size_t(std::clamp(q, 0.0, 1.0) * double(v.size() - 1));
    std::nth_element(v.begin(), v.begin() + std::ptrdiff_t(k), v.end());
    return double(v[k]);
}

double niceStep(double span, int wanted) {
    const double raw = span / std::max(wanted, 1);
    const double power = std::pow(10.0, std::floor(std::log10(raw)));
    for (double factor : {1.0, 2.0, 5.0, 10.0}) {
        if (factor * power >= raw)
            return factor * power;
    }
    return 10.0 * power;
}

struct LevelLine {
    double belowDb;
    QString text;
    bool anchor;
};

std::vector<LevelLine> levelLines(const QString& unit, double s9Below, double spanDb) {
    std::vector<LevelLine> lines;
    const auto add = [&](double d, const QString& text, bool anchor = false) {
        if (d >= 0.0 && d <= spanDb)
            lines.push_back({d, text, anchor});
    };
    if (unit == QLatin1String("s")) {
        add(s9Below, QStringLiteral("S9"), true);
        for (int s = 8; s >= 1; --s)
            add(s9Below + (9 - s) * kSUnitDb, QStringLiteral("S%1").arg(s));
        for (int plus = 10; plus <= 60; plus += 10)
            add(s9Below - plus, QStringLiteral("+%1").arg(plus));
        return lines;
    }
    if (unit != QLatin1String("dbm") && unit != QLatin1String("dbuv"))
        return lines;
    const double offset = unit == QLatin1String("dbuv") ? kDbmToDbuv : 0.0;
    const double top = kS9Dbm + offset + s9Below;
    const double bottom = top - spanDb;
    for (double value = std::ceil(bottom / 10.0) * 10.0; value <= top; value += 10.0)
        add(top - value, QString::number(int(value)));
    add(s9Below, QString::number(int(std::lround(kS9Dbm + offset))), true);
    return lines;
}

QString peakText(int mode, double hz, double belowDb, double s9Below) {
    if (mode == 0)
        return {};
    if (mode != 1 && mode != 2 && mode != 3)
        return QString::number(hz / 1e6, 'f', 3);
    if (!std::isfinite(s9Below))
        return QStringLiteral("-%1 dB").arg(std::lround(belowDb));
    const double overS9 = s9Below - belowDb;
    if (mode == 2)
        return QStringLiteral("%1 dBm").arg(std::lround(kS9Dbm + overS9));
    if (mode == 3)
        return QStringLiteral("%1 dBµV").arg(std::lround(kS9Dbm + overS9 + kDbmToDbuv));
    if (overS9 >= 0.5)
        return QStringLiteral("S9+%1").arg(std::lround(overS9));
    return QStringLiteral("S%1").arg(std::clamp(std::lround(9.0 + overS9 / kSUnitDb), 0L, 9L));
}

} // namespace

SgScope::SgScope(QQuickItem* parent) : QQuickPaintedItem(parent) {
    setAntialiasing(true);
    setOpaquePainting(true);
    setFillColor(QColor(0x04, 0x06, 0x12)); // scopeFill
    for (int level = 0; level <= kMaxLevel; ++level)
        palette_[std::size_t(level)] = colormap(double(level) / kMaxLevel);
    connect(this, &SgScope::changed, this, [this] { update(); });
}

void SgScope::clear() {
    last_.clear();
    curve_.clear();
    peaks_.clear();
    levels_.clear();
    levelsWidth_ = 0;
    history_ = QImage();
    update();
}

void SgScope::addSweep(const QVariantList& levels, double lowHz, double highHz, const QVariantList& peaks) {
    if (levels.isEmpty() || !(highHz > lowHz))
        return;
    const int width = int(levels.size());
    std::vector<unsigned char> points(static_cast<std::size_t>(width));
    for (int i = 0; i < width; ++i)
        points[std::size_t(i)] = static_cast<unsigned char>(std::clamp(levels[i].toInt(), 0, 255));
    if (levelsWidth_ != width || std::abs((highHz - lowHz) - (highHz_ - lowHz_)) > 0.5) {
        levelsWidth_ = width;
        levels_.assign(std::size_t(width) * kHistoryRows, 0);
        history_ = QImage();
        newestRow_ = 0;
        wfFloor_ = 0.0;
        wfCeiling_ = kMaxLevel;
    }
    if (lowHz != lowHz_ || highHz != highHz_) {
        curve_.clear();
        lowHz_ = lowHz;
        highHz_ = highHz;
    }
    // Colour tracking: floor = 10 % quantile, ceiling = 99 % quantile, 12 % per frame, at least 12 levels.
    const double quiet = quantile(points, 0.10);
    const double loud = quantile(points, 0.99);
    wfFloor_ += (quiet - wfFloor_) * kAdaptRate;
    wfCeiling_ += (std::max(loud, quiet + kAdaptMinSpan) - wfCeiling_) * kAdaptRate;
    const double span = std::max(wfCeiling_ - wfFloor_, 1.0);
    newestRow_ = (newestRow_ + kHistoryRows - 1) % kHistoryRows;
    unsigned char* row = levels_.data() + std::size_t(newestRow_) * std::size_t(width);
    for (int i = 0; i < width; ++i) {
        const double t = std::clamp((points[std::size_t(i)] - wfFloor_) / span, 0.0, 1.0);
        row[i] = static_cast<unsigned char>(std::lround(t * kMaxLevel));
    }
    if (!history_.isNull())
        renderRow(newestRow_);
    // Smoothing: rise with min(1, 2*alpha), fall with alpha.
    const double alpha = std::clamp(smoothing_, 0.0, 1.0);
    if (alpha >= 1.0 || curve_.size() != points.size()) {
        curve_.assign(points.begin(), points.end());
    } else {
        const double up = std::min(1.0, 2.0 * alpha);
        for (std::size_t i = 0; i < points.size(); ++i) {
            const float now = points[i];
            curve_[i] += float((now > curve_[i] ? up : alpha) * (now - curve_[i]));
        }
    }
    last_ = std::move(points);
    peaks_.clear();
    for (const QVariant& p : peaks)
        peaks_.push_back(p.toInt());
    update();
}

double SgScope::xOf(double hz) const {
    if (!(highHz_ > lowHz_))
        return -1.0;
    return (hz - lowHz_) / (highHz_ - lowHz_) * width();
}

void SgScope::paint(QPainter* painter) {
    const QRectF all(0, 0, width(), height());
    const double split = std::round(height() * spectrumFraction_);
    const QRectF top(0, 0, width(), split);
    const QRectF bottom(0, split, width(), height() - split);
    painter->fillRect(all, kBackground);
    paintSpectrum(painter, top);
    paintWaterfall(painter, bottom);
    paintMarkers(painter, all);
    paintScale(painter, top);
    paintLevels(painter, top);
    paintPeaks(painter, top);
}

void SgScope::paintSpectrum(QPainter* painter, const QRectF& area) {
    painter->fillRect(area, kBackground);
    // Grid every 6 dB in the curve colour at 10 % opacity; double it when spacing is below 6 px.
    if (rangeDb_ > 0.0) {
        double stepDb = kSUnitDb;
        while (area.height() * stepDb / rangeDb_ < 6.0)
            stepDb *= 2.0;
        QColor grid = kCurve;
        grid.setAlphaF(0.10f);
        painter->setPen(QPen(grid, 1.0));
        for (double db = stepDb; db < rangeDb_; db += stepDb) {
            const double y = std::round(area.top() + area.height() * db / rangeDb_) + 0.5;
            painter->drawLine(QPointF(area.left(), y), QPointF(area.right(), y));
        }
    }
    if (curve_.empty())
        return;
    // Per pixel the peak of the columns below it.
    const int pixels = std::max(1, int(area.width()));
    const int n = int(curve_.size());
    QPolygonF line(pixels);
    QVector<QLineF> fill(pixels);
    for (int px = 0; px < pixels; ++px) {
        const int from = int(std::floor(double(px) * n / pixels));
        const int to = std::max(from + 1, int(std::floor(double(px + 1) * n / pixels)));
        float level = 0.0F;
        for (int i = from; i < std::min(to, n); ++i)
            level = std::max(level, curve_[std::size_t(i)]);
        const double x = area.left() + px + 0.5;
        const double y = area.bottom() - area.height() * std::min(double(level), double(kMaxLevel)) / kMaxLevel;
        line[px] = QPointF(x, y);
        fill[px] = QLineF(x, y, x, area.bottom());
    }
    // Fill: vertical 1 px lines, gradient from the curve median - 6 px (70 %) to the bottom edge (22 %).
    std::vector<double> ys(std::size_t(line.size()));
    for (int i = 0; i < line.size(); ++i)
        ys[std::size_t(i)] = line[i].y();
    std::nth_element(ys.begin(), ys.begin() + std::ptrdiff_t(ys.size() / 2), ys.end());
    const double floorY = std::clamp(ys[ys.size() / 2] - 6.0, area.top(), area.bottom());
    QLinearGradient shade(QPointF(0, floorY), QPointF(0, area.bottom()));
    QColor strong = kCurve;
    strong.setAlphaF(0.70f);
    QColor weak = kCurve;
    weak.setAlphaF(0.22f);
    shade.setColorAt(0.0, strong);
    shade.setColorAt(1.0, weak);
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, false);
    painter->setPen(QPen(QBrush(shade), 1.0));
    painter->drawLines(fill);
    painter->setPen(QPen(kCurve, 1.0));
    painter->drawPolyline(line);
    painter->restore();
}

void SgScope::renderRow(int row) {
    const int n = levelsWidth_;
    const int pixels = history_.width();
    const unsigned char* levels = levels_.data() + std::size_t(row) * std::size_t(n);
    auto* out = reinterpret_cast<QRgb*>(history_.scanLine(row));
    // Per pixel the rounded mean of the columns below it.
    for (int px = 0; px < pixels; ++px) {
        const int from = int(qint64(px) * n / pixels);
        const int to = std::min(n, std::max(from + 1, int(qint64(px + 1) * n / pixels)));
        int sum = 0;
        for (int i = from; i < to; ++i)
            sum += int(levels[i]);
        const int level = (sum + (to - from) / 2) / std::max(1, to - from);
        out[px] = palette_[std::size_t(std::min(level, kMaxLevel))];
    }
}

void SgScope::paintWaterfall(QPainter* painter, const QRectF& area) {
    if (levelsWidth_ <= 0 || area.height() <= 0)
        return;
    const double ratio = window() != nullptr ? window()->effectiveDevicePixelRatio() : 1.0;
    const int pixels = std::max(1, int(std::lround(area.width() * ratio)));
    if (history_.width() != pixels) {
        history_ = QImage(pixels, kHistoryRows, QImage::Format_RGB32);
        for (int row = 0; row < kHistoryRows; ++row)
            renderRow(row);
    }
    // One row per device pixel, newest at the top.
    const int wanted = std::max(1, int(std::lround(area.height() * ratio)));
    const int shown = std::min(wanted, int(kHistoryRows));
    const double rowHeight = area.height() / wanted;
    const int firstPart = std::min(shown, kHistoryRows - newestRow_);
    const int secondPart = shown - firstPart;
    painter->setRenderHint(QPainter::SmoothPixmapTransform, false);
    painter->drawImage(QRectF(area.left(), area.top(), area.width(), firstPart * rowHeight), history_,
                       QRectF(0, newestRow_, history_.width(), firstPart));
    if (secondPart > 0)
        painter->drawImage(QRectF(area.left(), area.top() + firstPart * rowHeight, area.width(), secondPart * rowHeight),
                           history_, QRectF(0, 0, history_.width(), secondPart));
}

void SgScope::paintMarkers(QPainter* painter, const QRectF& area) {
    if (!(highHz_ > lowHz_) || vfoHz_ <= 0.0)
        return;
    const double x = xOf(vfoHz_);
    // Passband only for USB/LSB: white 28/255.
    if (filterWidthHz_ > 0.0 && (mode_.startsWith(QLatin1String("USB")) || mode_.startsWith(QLatin1String("LSB")))) {
        const double edge = xOf(mode_.startsWith(QLatin1String("USB")) ? vfoHz_ + filterWidthHz_ : vfoHz_ - filterWidthHz_);
        painter->fillRect(QRectF(QPointF(std::min(x, edge), area.top()), QPointF(std::max(x, edge), area.bottom())),
                          QColor(255, 255, 255, 28));
    }
    if (x >= area.left() && x <= area.right()) {
        painter->setPen(QPen(kVfo, 1.0));
        painter->drawLine(QPointF(x, area.top()), QPointF(x, area.bottom()));
        if (!vfoName_.isEmpty())
            paintMarkerLabel(painter, area, x, vfoName_);
    }
    if (splitHz_ > 0.0) {
        const double sx = xOf(splitHz_);
        if (sx >= area.left() && sx <= area.right()) {
            QPen dashed(kVfo, 1.0);
            dashed.setStyle(Qt::DashLine);
            painter->setPen(dashed);
            painter->drawLine(QPointF(sx, area.top()), QPointF(sx, area.bottom()));
            paintMarkerLabel(painter, area, sx, splitName_ + QStringLiteral(" TX"));
        }
    }
}

void SgScope::paintMarkerLabel(QPainter* painter, const QRectF& area, double x, const QString& text) {
    QFont font = painter->font();
    font.setPixelSize(10);
    font.setBold(true);
    painter->setFont(font);
    const double w = painter->fontMetrics().horizontalAdvance(text) + 4.0;
    const double h = 12.0;
    const bool left = x > area.left() + area.width() * 0.9;
    const QRectF box(left ? x - w - 1.0 : x + 1.0, area.top() + 14.0, w, h);
    painter->fillRect(box, QColor(4, 6, 18, 180));
    painter->setPen(kVfo);
    painter->drawText(box, Qt::AlignCenter, text);
}

void SgScope::paintScale(QPainter* painter, const QRectF& area) {
    if (!(highHz_ > lowHz_))
        return;
    const double step = niceStep(highHz_ - lowHz_, std::max(2, int(area.width() / 110)));
    QFont font = painter->font();
    font.setPixelSize(11);
    painter->setFont(font);
    const int decimals = step >= 1000.0 ? 0 : (step >= 100.0 ? 1 : 2);
    for (double hz = std::ceil(lowHz_ / step) * step; hz <= highHz_; hz += step) {
        const double x = xOf(hz);
        painter->setPen(QPen(QColor(0x3c, 0x4b, 0x64), 1.0)); // scaleLine
        painter->drawLine(QPointF(x, area.top()), QPointF(x, area.bottom()));
        const double khz = std::fmod(hz, 1e6) / 1000.0;
        painter->setPen(QColor(0xaa, 0xb9, 0xd2)); // scaleText
        painter->drawText(QPointF(x + 3, area.top() + 12), QString::number(khz, 'f', decimals));
    }
}

void SgScope::paintLevels(QPainter* painter, const QRectF& area) {
    if (unit_.isEmpty() || !std::isfinite(s9BelowDb_) || rangeDb_ <= 0.0)
        return;
    QFont font = painter->font();
    font.setPixelSize(10);
    painter->setFont(font);
    constexpr double kLabelGap = 11.0;
    constexpr double kAxisHeight = 16.0;
    std::vector<LevelLine> lines = levelLines(unit_, s9BelowDb_, rangeDb_);
    std::stable_sort(lines.begin(), lines.end(), [](const LevelLine& a, const LevelLine& b) { return a.anchor > b.anchor; });
    std::vector<double> labelled;
    for (const LevelLine& line : lines) {
        const double y = area.top() + area.height() * line.belowDb / rangeDb_;
        if (y < area.top() + kAxisHeight && !line.anchor)
            continue;
        if (std::any_of(labelled.begin(), labelled.end(), [y](double other) { return std::abs(other - y) < kLabelGap; }))
            continue;
        labelled.push_back(y);
        painter->setPen(QPen(line.anchor ? QColor(255, 200, 87, 150) : QColor(255, 255, 255, 40), 1.0));
        painter->drawLine(QPointF(area.left() + 30, y), QPointF(area.right(), y));
        painter->setPen(line.anchor ? QColor(255, 200, 87) : QColor(170, 180, 200));
        painter->drawText(QRectF(area.left() + 2, y - 7, 28, 14), Qt::AlignLeft | Qt::AlignVCenter, line.text);
    }
}

void SgScope::paintPeaks(QPainter* painter, const QRectF& area) {
    if (peaks_.empty() || last_.empty() || !(highHz_ > lowHz_))
        return;
    const int n = int(last_.size());
    QFont font = painter->font();
    font.setPixelSize(10);
    painter->setFont(font);
    std::vector<QRectF> taken;
    for (int column : peaks_) {
        if (column < 0 || column >= n)
            continue;
        const int level = std::min(int(last_[std::size_t(column)]), kMaxLevel);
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
        if (text.isEmpty())
            continue;
        const double textWidth = painter->fontMetrics().horizontalAdvance(text) + 4.0;
        const QRectF box(x - textWidth / 2, std::max(area.top(), y - 23), textWidth, 12);
        if (std::none_of(taken.begin(), taken.end(), [&box](const QRectF& other) { return other.intersects(box); })) {
            taken.push_back(box);
            painter->setPen(QColor(255, 220, 140));
            painter->drawText(box, Qt::AlignHCenter | Qt::AlignVCenter, text);
        }
    }
}
