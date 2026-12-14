#include "DishImageProvider.hpp"
#include <QDateTime>
#include <QFileInfo>
#include <QImageReader>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QUrl>
#include <QUrlQuery>
#include <algorithm>
#include <cmath>

namespace Olkha {

DishImageProvider::DishImageProvider()
    : QQuickImageProvider(QQuickImageProvider::Image)
    , sourceCache_(32) {}

QImage DishImageProvider::loadSourceImage(const QString& srcSpec) {
    if (srcSpec.isEmpty()) {
        return QImage{};
    }

    QString fsPath;
    QString cacheKey;
    if (srcSpec.startsWith(QLatin1String("qrc:/"))) {
        fsPath = QStringLiteral(":/") + srcSpec.mid(5);
        cacheKey = fsPath;
    } else {
        const QUrl url(srcSpec);
        fsPath = url.isLocalFile() ? url.toLocalFile() : srcSpec;
        const QFileInfo fi(fsPath);
        if (!fi.exists() || !fi.isFile()) {
            return QImage{};
        }
        cacheKey = fsPath + QLatin1Char('|') + QString::number(fi.lastModified().toMSecsSinceEpoch());
    }

    {
        QMutexLocker lock(&cacheMutex_);
        if (const QImage* cached = sourceCache_.object(cacheKey)) {
            return *cached;
        }
    }

    QImageReader reader(fsPath);
    reader.setAutoTransform(true);
    QImage img = reader.read();
    if (img.isNull()) {
        return QImage{};
    }
    if (img.format() != QImage::Format_ARGB32_Premultiplied) {
        img = img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    }

    {
        QMutexLocker lock(&cacheMutex_);
        sourceCache_.insert(cacheKey, new QImage(img));
    }
    return img;
}

QImage DishImageProvider::requestImage(const QString& id, QSize* size, const QSize& requestedSize) {
    const QUrl parsed(QStringLiteral("http://local/") + id);
    const QUrlQuery query(parsed);

    const QString srcSpec = query.queryItemValue(QStringLiteral("src"), QUrl::FullyDecoded).trimmed();
    if (srcSpec.isEmpty()) {
        return QImage{};
    }

    const QImage src = loadSourceImage(srcSpec);
    if (src.isNull() || src.width() <= 0 || src.height() <= 0) {
        return QImage{};
    }

    const QString mode = query.queryItemValue(QStringLiteral("mode"));
    const double logicalW = std::max(1.0, query.queryItemValue(QStringLiteral("w")).toDouble());
    const double logicalH = std::max(1.0, query.queryItemValue(QStringLiteral("h")).toDouble());
    const double radiusLogical = std::max(0.0, query.queryItemValue(QStringLiteral("r")).toDouble());
    const double zoomScale = std::clamp(
        query.hasQueryItem(QStringLiteral("sc")) ? query.queryItemValue(QStringLiteral("sc")).toDouble() : 1.0,
        0.5, 3.0);
    const double offsetYLogical = query.queryItemValue(QStringLiteral("oy")).toDouble();
    const bool drawGradient = query.queryItemValue(QStringLiteral("grad")) == QLatin1String("1");

    QSize outSize = requestedSize;
    if (!outSize.isValid() || outSize.width() <= 0 || outSize.height() <= 0) {
        outSize = QSize(
            std::max(16, static_cast<int>(std::round(logicalW > 1.0 ? logicalW : 164.0))),
            std::max(16, static_cast<int>(std::round(logicalH > 1.0 ? logicalH : 172.0))));
    }
    outSize.setWidth(std::clamp(outSize.width(), 16, 1600));
    outSize.setHeight(std::clamp(outSize.height(), 16, 1600));

    const double pxScale = (logicalW > 1.0) ? (static_cast<double>(outSize.width()) / logicalW) : 1.0;
    const double radiusPx = radiusLogical * pxScale;
    const double offsetYPx = offsetYLogical * pxScale;

    QImage canvas(outSize, QImage::Format_ARGB32_Premultiplied);
    canvas.fill(Qt::transparent);

    QPainter painter(&canvas);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform, true);

    if (radiusPx > 0.5) {
        QPainterPath clipPath;
        clipPath.addRoundedRect(QRectF(0.0, 0.0, outSize.width(), outSize.height()), radiusPx, radiusPx);
        painter.setClipPath(clipPath);
    }

    if (mode == QLatin1String("hero")) {
        // Чистое чёткое фото во всю ширину (PreserveAspectCrop) без бокового размытия
        const double baseScale = std::max(
            static_cast<double>(outSize.width()) / src.width(),
            static_cast<double>(outSize.height()) / src.height()) * zoomScale;
        const double drawW = src.width() * baseScale;
        const double drawH = src.height() * baseScale;
        const double drawX = (outSize.width() - drawW) * 0.5;
        const double drawY = (outSize.height() - drawH) * 0.5 + offsetYPx;
        painter.drawImage(QRectF(drawX, drawY, drawW, drawH), src);

        // Деликатная нижняя виньетка
        if (drawGradient) {
            const double vh = outSize.height() * 0.22;
            QLinearGradient vig(0.0, outSize.height() - vh, 0.0, outSize.height());
            vig.setColorAt(0.0, QColor(16, 14, 12, 0));
            vig.setColorAt(1.0, QColor(16, 14, 12, 110));
            painter.fillRect(QRectF(0.0, outSize.height() - vh, outSize.width(), vh), vig);
        }
    } else {
        // Компактная миниатюра с PreserveAspectCrop + настраиваемым зумом и смещением
        const double baseScale = std::max(
            static_cast<double>(outSize.width()) / src.width(),
            static_cast<double>(outSize.height()) / src.height()) * zoomScale;
        const double drawW = src.width() * baseScale;
        const double drawH = src.height() * baseScale;
        const double drawX = (outSize.width() - drawW) * 0.5;
        const double drawY = (outSize.height() - drawH) * 0.5 + offsetYPx;
        painter.drawImage(QRectF(drawX, drawY, drawW, drawH), src);

        if (drawGradient) {
            const double gh = outSize.height() * 0.42;
            QLinearGradient grad(0.0, outSize.height() - gh, 0.0, outSize.height());
            grad.setColorAt(0.00, QColor(16, 14, 12, 0));
            grad.setColorAt(0.55, QColor(16, 14, 12, 150));
            grad.setColorAt(1.00, QColor(16, 14, 12, 236));
            painter.fillRect(QRectF(0.0, outSize.height() - gh, outSize.width(), gh), grad);
        }
    }

    painter.end();

    if (size) {
        *size = canvas.size();
    }
    return canvas;
}

} // namespace Olkha
