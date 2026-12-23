// Shows a QImage as large as fits, never larger than four times, with its
// proportions. For pictures that come from C++ (digital SSTV).
#pragma once

#include <algorithm>

#include <QImage>
#include <QPainter>
#include <QQuickPaintedItem>
#include <QtQml/qqmlregistration.h>

namespace styxmtr::app {

class PictureView : public QQuickPaintedItem {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QImage image READ image WRITE setImage NOTIFY imageChanged)
    Q_PROPERTY(bool empty READ empty NOTIFY imageChanged)

public:
    explicit PictureView(QQuickItem* parent = nullptr) : QQuickPaintedItem(parent) {}

    QImage image() const { return image_; }
    bool empty() const { return image_.isNull(); }
    void setImage(const QImage& image) {
        image_ = image;
        update();
        Q_EMIT imageChanged();
    }

    void paint(QPainter* painter) override {
        if (image_.isNull()) {
            return;
        }
        const QSizeF size = QSizeF(image_.size());
        const double scale = std::min({width() / size.width(), height() / size.height(), 4.0});
        const QSizeF shown = size * scale;
        painter->setRenderHint(QPainter::SmoothPixmapTransform);
        painter->drawImage(QRectF(QPointF((width() - shown.width()) / 2, (height() - shown.height()) / 2), shown),
                           image_);
    }

Q_SIGNALS:
    void imageChanged();

private:
    QImage image_;
};

} // namespace styxmtr::app
