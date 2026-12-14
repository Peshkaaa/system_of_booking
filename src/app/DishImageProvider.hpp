#ifndef OLKHA_APP_DISH_IMAGE_PROVIDER_HPP
#define OLKHA_APP_DISH_IMAGE_PROVIDER_HPP

#include <QCache>
#include <QImage>
#include <QMutex>
#include <QQuickImageProvider>
#include <QString>

namespace Olkha {

// Высокопроизводительный 0-FBO провайдер фото блюд:
// рендерит сглаженные скруглённые углы, crop-зум, нижний градиент и бесшовную
// широкую «гастрономическую сцену» для попапа без GPU FBO-слоёв и конфликтов с Canvas.
class DishImageProvider : public QQuickImageProvider {
public:
    DishImageProvider();

    QImage requestImage(const QString& id, QSize* size, const QSize& requestedSize) override;

private:
    QImage loadSourceImage(const QString& srcSpec);

    QMutex cacheMutex_;
    QCache<QString, QImage> sourceCache_;
};

} // namespace Olkha

#endif // OLKHA_APP_DISH_IMAGE_PROVIDER_HPP
