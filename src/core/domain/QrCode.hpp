#ifndef OLKHA_QR_CODE_HPP
#define OLKHA_QR_CODE_HPP

#include <QByteArray>
#include <QString>
#include <cstdint>
#include <vector>

namespace Olkha {

struct QrMatrix {
    int version = 0;               // Версия QR 1..10 (0 = невалидная матрица)
    int size = 0;                  // 17 + 4 * version (21..57)
    int maskPattern = 0;           // Оптимальная маска ISO 0..7
    std::vector<uint8_t> modules;  // Построчно size * size: 0 = светлый, 1 = тёмный

    [[nodiscard]] bool isValid() const noexcept {
        return version >= 1 && size > 0 && static_cast<int>(modules.size()) == size * size;
    }

    [[nodiscard]] bool module(int row, int col) const noexcept {
        if (row < 0 || row >= size || col < 0 || col >= size) return false;
        return modules[static_cast<size_t>(row * size + col)] != 0U;
    }
};

// Чистая C++20 реализация стандарта ISO/IEC 18004:
// режим Byte (UTF-8), уровень коррекции ошибок M (15%), версии 1..10 (до 213 байт)
class QrCode {
public:
    static constexpr int MIN_VERSION = 1;
    static constexpr int MAX_VERSION = 10;
    static constexpr int MAX_BYTE_CAPACITY_M = 213;

    [[nodiscard]] static QrMatrix encodeText(const QString& text);
    [[nodiscard]] static QrMatrix encodeBytes(const QByteArray& bytes);

    // Спецификационные хелперы ISO/IEC 18004 (используются также при верификации в тестах)
    [[nodiscard]] static std::vector<int> alignmentPatternCenters(int version);
    [[nodiscard]] static uint16_t encodeFormatBitsM(int maskPattern) noexcept;
    [[nodiscard]] static uint32_t encodeVersionBits(int version) noexcept;
    [[nodiscard]] static bool applyMaskCondition(int maskPattern, int row, int col) noexcept;
};

} // namespace Olkha

#endif // OLKHA_QR_CODE_HPP
