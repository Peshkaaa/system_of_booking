#include "QrCode.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace Olkha {

namespace {

// Таблица спецификации ISO/IEC 18004 (Table 1 & Table 9) для ECC Level M, версии 1..10
struct VersionSpecM {
    int totalCodewords;
    int ecCodewordsPerBlock;
    int numBlocksGroup1;
    int dataCwGroup1;
    int numBlocksGroup2;
    int dataCwGroup2;
    int remainderBits;

    [[nodiscard]] constexpr int totalDataCodewords() const noexcept {
        return numBlocksGroup1 * dataCwGroup1 + numBlocksGroup2 * dataCwGroup2;
    }
};

constexpr std::array<VersionSpecM, 10> kVersionSpecsM = {{
    // V1:  26 cw, 16 data, 10 EC (1x16)
    {  26, 10, 1, 16, 0,  0, 0 },
    // V2:  44 cw, 28 data, 16 EC (1x28)
    {  44, 16, 1, 28, 0,  0, 7 },
    // V3:  70 cw, 44 data, 26 EC (1x44)
    {  70, 26, 1, 44, 0,  0, 7 },
    // V4: 100 cw, 64 data, 18 EC/block (2x32)
    { 100, 18, 2, 32, 0,  0, 7 },
    // V5: 134 cw, 86 data, 24 EC/block (2x43)
    { 134, 24, 2, 43, 0,  0, 7 },
    // V6: 172 cw, 108 data, 16 EC/block (4x27)
    { 172, 16, 4, 27, 0,  0, 7 },
    // V7: 196 cw, 124 data, 18 EC/block (4x31)
    { 196, 18, 4, 31, 0,  0, 0 },
    // V8: 242 cw, 154 data, 22 EC/block (2x38 + 2x39)
    { 242, 22, 2, 38, 2, 39, 0 },
    // V9: 292 cw, 182 data, 22 EC/block (3x36 + 2x37)
    { 292, 22, 3, 36, 2, 37, 0 },
    // V10: 346 cw, 216 data, 26 EC/block (4x43 + 1x44)
    { 346, 26, 4, 43, 1, 44, 0 }
}};

// Умножение в конечном поле GF(2^8) с неприводимым полиномом x^8 + x^4 + x^3 + x^2 + 1 (0x11D)
[[nodiscard]] constexpr uint8_t gfMul(uint8_t a, uint8_t b) noexcept {
    uint8_t res = 0U;
    for (int i = 0; i < 8; ++i) {
        if ((b & 1U) != 0U) {
            res ^= a;
        }
        const bool hi = (a & 0x80U) != 0U;
        a = static_cast<uint8_t>(a << 1U);
        if (hi) {
            a ^= 0x1DU;
        }
        b = static_cast<uint8_t>(b >> 1U);
    }
    return res;
}

// Порождающий полином Рида–Соломона степени degree: prod_{i=0}^{degree-1} (x - alpha^i)
// Возвращает коэффициенты длины (degree + 1), где gen[0] == 1 (старшая степень).
[[nodiscard]] std::vector<uint8_t> rsGeneratorPolynomial(int degree) {
    std::vector<uint8_t> gen = {1U};
    gen.reserve(static_cast<size_t>(degree) + 1U);
    uint8_t root = 1U;
    for (int i = 0; i < degree; ++i) {
        gen.push_back(0U);
        for (int k = static_cast<int>(gen.size()) - 1; k >= 1; --k) {
            gen[static_cast<size_t>(k)] ^= gfMul(gen[static_cast<size_t>(k - 1)], root);
        }
        root = gfMul(root, 2U);
    }
    return gen;
}

// Вычисление ecCount байтов коррекции ошибок Рида–Соломона для одного блока данных
[[nodiscard]] std::vector<uint8_t> rsComputeRemainder(const std::vector<uint8_t>& dataBlock,
                                                      const std::vector<uint8_t>& gen,
                                                      int ecCount) {
    std::vector<uint8_t> rem(static_cast<size_t>(ecCount), 0U);
    for (const uint8_t byte : dataBlock) {
        const uint8_t factor = static_cast<uint8_t>(byte ^ rem[0]);
        std::move(rem.begin() + 1, rem.end(), rem.begin());
        rem.back() = 0U;
        for (int i = 0; i < ecCount; ++i) {
            rem[static_cast<size_t>(i)] ^= gfMul(gen[static_cast<size_t>(i + 1)], factor);
        }
    }
    return rem;
}

void appendBits(std::vector<uint8_t>& bits, uint32_t value, int bitCount) {
    for (int i = bitCount - 1; i >= 0; --i) {
        bits.push_back(static_cast<uint8_t>((value >> i) & 1U));
    }
}

void setFunctionModule(std::vector<uint8_t>& modules,
                       std::vector<uint8_t>& isFunction,
                       int size,
                       int row,
                       int col,
                       bool dark) {
    if (row < 0 || row >= size || col < 0 || col >= size) return;
    const size_t idx = static_cast<size_t>(row * size + col);
    modules[idx] = dark ? 1U : 0U;
    isFunction[idx] = 1U;
}

void drawFinderWithSeparator(std::vector<uint8_t>& modules,
                             std::vector<uint8_t>& isFunction,
                             int size,
                             int topRow,
                             int leftCol) {
    for (int dr = -1; dr <= 7; ++dr) {
        for (int dc = -1; dc <= 7; ++dc) {
            const int r = topRow + dr;
            const int c = leftCol + dc;
            if (r < 0 || r >= size || c < 0 || c >= size) continue;
            const int dist = std::max(std::abs(dr - 3), std::abs(dc - 3));
            const bool dark = (dist != 2 && dist != 4);
            setFunctionModule(modules, isFunction, size, r, c, dark);
        }
    }
}

void drawAlignmentPattern(std::vector<uint8_t>& modules,
                          std::vector<uint8_t>& isFunction,
                          int size,
                          int centerRow,
                          int centerCol) {
    for (int dr = -2; dr <= 2; ++dr) {
        for (int dc = -2; dc <= 2; ++dc) {
            const int dist = std::max(std::abs(dr), std::abs(dc));
            setFunctionModule(modules, isFunction, size, centerRow + dr, centerCol + dc, dist != 1);
        }
    }
}

void drawFormatBits(std::vector<uint8_t>& modules,
                    std::vector<uint8_t>& isFunction,
                    int size,
                    uint16_t formatBits) {
    auto bitAt = [formatBits](int bitPos) noexcept -> bool {
        return ((formatBits >> bitPos) & 1U) != 0U;
    };

    // Копия 1 вокруг левого верхнего поискового узора (ISO/IEC 18004 Fig. 25)
    for (int c = 0; c <= 5; ++c) {
        setFunctionModule(modules, isFunction, size, 8, c, bitAt(14 - c));
    }
    setFunctionModule(modules, isFunction, size, 8, 7, bitAt(8));
    setFunctionModule(modules, isFunction, size, 8, 8, bitAt(7));
    setFunctionModule(modules, isFunction, size, 7, 8, bitAt(6));
    for (int r = 0; r <= 5; ++r) {
        setFunctionModule(modules, isFunction, size, r, 8, bitAt(r));
    }

    // Копия 2: левый нижний столбец 8 (биты 14..8) + тёмный модуль (4*version + 9, 8)
    for (int k = 0; k < 7; ++k) {
        setFunctionModule(modules, isFunction, size, size - 1 - k, 8, bitAt(14 - k));
    }
    setFunctionModule(modules, isFunction, size, size - 8, 8, true);

    // Копия 2: правая верхняя строка 8 (биты 7..0)
    for (int k = 0; k < 8; ++k) {
        setFunctionModule(modules, isFunction, size, 8, size - 8 + k, bitAt(7 - k));
    }
}

void drawVersionBits(std::vector<uint8_t>& modules,
                     std::vector<uint8_t>& isFunction,
                     int size,
                     int version) {
    if (version < 7) return;
    const uint32_t bits = QrCode::encodeVersionBits(version);
    for (int i = 0; i < 18; ++i) {
        const bool dark = ((bits >> i) & 1U) != 0U;
        const int a = size - 11 + (i % 3);
        const int b = i / 3;
        // Нижне-левый блок (3 строки × 6 столбцов)
        setFunctionModule(modules, isFunction, size, a, b, dark);
        // Верхне-правый блок (6 строк × 3 столбца)
        setFunctionModule(modules, isFunction, size, b, a, dark);
    }
}

// Подсчёт штрафа по 4 правилам ISO/IEC 18004 Section 7.8.3.1 (N1=3, N2=3, N3=40, N4=10)
[[nodiscard]] int computePenaltyScore(const std::vector<uint8_t>& modules, int size) noexcept {
    int penalty = 0;

    // Правило 1: 5 и более подряд одинаковых модулей в строках и столбцах
    for (int r = 0; r < size; ++r) {
        uint8_t prev = modules[static_cast<size_t>(r * size)];
        int run = 1;
        for (int c = 1; c < size; ++c) {
            const uint8_t cur = modules[static_cast<size_t>(r * size + c)];
            if (cur == prev) {
                ++run;
            } else {
                if (run >= 5) penalty += 3 + (run - 5);
                prev = cur;
                run = 1;
            }
        }
        if (run >= 5) penalty += 3 + (run - 5);
    }

    for (int c = 0; c < size; ++c) {
        uint8_t prev = modules[static_cast<size_t>(c)];
        int run = 1;
        for (int r = 1; r < size; ++r) {
            const uint8_t cur = modules[static_cast<size_t>(r * size + c)];
            if (cur == prev) {
                ++run;
            } else {
                if (run >= 5) penalty += 3 + (run - 5);
                prev = cur;
                run = 1;
            }
        }
        if (run >= 5) penalty += 3 + (run - 5);
    }

    // Правило 2: одноцветные блоки 2×2
    for (int r = 0; r < size - 1; ++r) {
        for (int c = 0; c < size - 1; ++c) {
            const uint8_t v = modules[static_cast<size_t>(r * size + c)];
            if (v == modules[static_cast<size_t>(r * size + c + 1)] &&
                v == modules[static_cast<size_t>((r + 1) * size + c)] &&
                v == modules[static_cast<size_t>((r + 1) * size + c + 1)]) {
                penalty += 3;
            }
        }
    }

    // Правило 3: ложные поисковые паттерны 1:1:3:1:1 со светлым полем 4 модуля
    constexpr std::array<uint8_t, 11> kPatA = {1U, 0U, 1U, 1U, 1U, 0U, 1U, 0U, 0U, 0U, 0U};
    constexpr std::array<uint8_t, 11> kPatB = {0U, 0U, 0U, 0U, 1U, 0U, 1U, 1U, 1U, 0U, 1U};

    for (int r = 0; r < size; ++r) {
        for (int c = 0; c <= size - 11; ++c) {
            bool matchA = true;
            bool matchB = true;
            for (int k = 0; k < 11; ++k) {
                const uint8_t v = modules[static_cast<size_t>(r * size + c + k)];
                if (v != kPatA[static_cast<size_t>(k)]) matchA = false;
                if (v != kPatB[static_cast<size_t>(k)]) matchB = false;
            }
            if (matchA || matchB) penalty += 40;
        }
    }

    for (int c = 0; c < size; ++c) {
        for (int r = 0; r <= size - 11; ++r) {
            bool matchA = true;
            bool matchB = true;
            for (int k = 0; k < 11; ++k) {
                const uint8_t v = modules[static_cast<size_t>((r + k) * size + c)];
                if (v != kPatA[static_cast<size_t>(k)]) matchA = false;
                if (v != kPatB[static_cast<size_t>(k)]) matchB = false;
            }
            if (matchA || matchB) penalty += 40;
        }
    }

    // Правило 4: баланс тёмных и светлых модулей относительно 50% (шаг 5%)
    int darkCount = 0;
    for (const uint8_t m : modules) {
        darkCount += static_cast<int>(m != 0U);
    }
    const int total = size * size;
    const int diff = std::abs(darkCount * 20 - total * 10);
    const int k = (diff == 0) ? 0 : (diff - 1) / total;
    penalty += k * 10;

    return penalty;
}

} // namespace

std::vector<int> QrCode::alignmentPatternCenters(int version) {
    switch (version) {
        case 1:  return {};
        case 2:  return {6, 18};
        case 3:  return {6, 22};
        case 4:  return {6, 26};
        case 5:  return {6, 30};
        case 6:  return {6, 34};
        case 7:  return {6, 22, 38};
        case 8:  return {6, 24, 42};
        case 9:  return {6, 26, 46};
        case 10: return {6, 28, 50};
        default: return {};
    }
}

uint16_t QrCode::encodeFormatBitsM(int maskPattern) noexcept {
    // Для ECC Level M форматный индикатор ecFormatBits = 00 (0)
    const uint32_t data = static_cast<uint32_t>(maskPattern & 0x7);
    uint32_t rem = data << 10U;
    for (int i = 14; i >= 10; --i) {
        if ((rem & (1U << i)) != 0U) {
            rem ^= (0x537U << (i - 10));
        }
    }
    const uint16_t bch15 = static_cast<uint16_t>((data << 10U) | (rem & 0x3FFU));
    return static_cast<uint16_t>(bch15 ^ 0x5412U);
}

uint32_t QrCode::encodeVersionBits(int version) noexcept {
    if (version < 7 || version > 40) return 0U;
    uint32_t rem = static_cast<uint32_t>(version) << 12U;
    for (int i = 17; i >= 12; --i) {
        if ((rem & (1U << i)) != 0U) {
            rem ^= (0x1F25U << (i - 12));
        }
    }
    return (static_cast<uint32_t>(version) << 12U) | (rem & 0xFFFU);
}

bool QrCode::applyMaskCondition(int maskPattern, int row, int col) noexcept {
    switch (maskPattern) {
        case 0: return ((row + col) % 2) == 0;
        case 1: return (row % 2) == 0;
        case 2: return (col % 3) == 0;
        case 3: return ((row + col) % 3) == 0;
        case 4: return (((row / 2) + (col / 3)) % 2) == 0;
        case 5: return (((row * col) % 2) + ((row * col) % 3)) == 0;
        case 6: return ((((row * col) % 2) + ((row * col) % 3)) % 2) == 0;
        case 7: return ((((row + col) % 2) + ((row * col) % 3)) % 2) == 0;
        default: return false;
    }
}

QrMatrix QrCode::encodeText(const QString& text) {
    return encodeBytes(text.toUtf8());
}

QrMatrix QrCode::encodeBytes(const QByteArray& bytes) {
    const int byteCount = static_cast<int>(bytes.size());
    if (byteCount < 0 || byteCount > MAX_BYTE_CAPACITY_M) {
        return QrMatrix{};
    }

    // 1. Подбор минимальной версии 1..10 для режима Byte (0100) и ECC Level M
    int version = 0;
    for (int v = MIN_VERSION; v <= MAX_VERSION; ++v) {
        const auto& spec = kVersionSpecsM[static_cast<size_t>(v - 1)];
        const int countBits = (v <= 9) ? 8 : 16;
        const int neededBits = 4 + countBits + byteCount * 8;
        if (neededBits <= spec.totalDataCodewords() * 8) {
            version = v;
            break;
        }
    }
    if (version == 0) {
        return QrMatrix{};
    }

    const auto& spec = kVersionSpecsM[static_cast<size_t>(version - 1)];
    const int dataCwCapacity = spec.totalDataCodewords();
    const int dataBitCapacity = dataCwCapacity * 8;

    // 2. Формирование битового потока: mode (0100) + length + UTF-8 bytes + terminator + padding
    std::vector<uint8_t> bitStream;
    bitStream.reserve(static_cast<size_t>(dataBitCapacity));

    appendBits(bitStream, 0b0100U, 4);
    appendBits(bitStream, static_cast<uint32_t>(byteCount), (version <= 9) ? 8 : 16);
    for (int i = 0; i < byteCount; ++i) {
        appendBits(bitStream, static_cast<uint8_t>(bytes.at(i)), 8);
    }

    const int terminatorBits = std::min(4, dataBitCapacity - static_cast<int>(bitStream.size()));
    appendBits(bitStream, 0U, terminatorBits);

    const int alignBits = (8 - (static_cast<int>(bitStream.size()) % 8)) % 8;
    appendBits(bitStream, 0U, alignBits);

    std::vector<uint8_t> dataCodewords;
    dataCodewords.reserve(static_cast<size_t>(dataCwCapacity));
    for (size_t i = 0; i < bitStream.size(); i += 8U) {
        uint8_t b = 0U;
        for (size_t k = 0; k < 8U; ++k) {
            b = static_cast<uint8_t>((b << 1U) | (bitStream[i + k] & 1U));
        }
        dataCodewords.push_back(b);
    }

    int padToggle = 0;
    while (static_cast<int>(dataCodewords.size()) < dataCwCapacity) {
        dataCodewords.push_back((padToggle % 2 == 0) ? 0xECU : 0x11U);
        ++padToggle;
    }

    // 3. Разбиение на блоки и кодирование Рида–Соломона в GF(256)
    const int totalBlocks = spec.numBlocksGroup1 + spec.numBlocksGroup2;
    std::vector<std::vector<uint8_t>> dataBlocks;
    std::vector<std::vector<uint8_t>> ecBlocks;
    dataBlocks.reserve(static_cast<size_t>(totalBlocks));
    ecBlocks.reserve(static_cast<size_t>(totalBlocks));

    const std::vector<uint8_t> rsGen = rsGeneratorPolynomial(spec.ecCodewordsPerBlock);

    size_t offset = 0U;
    for (int b = 0; b < totalBlocks; ++b) {
        const int blockDataLen = (b < spec.numBlocksGroup1) ? spec.dataCwGroup1 : spec.dataCwGroup2;
        std::vector<uint8_t> block(dataCodewords.begin() + static_cast<ptrdiff_t>(offset),
                                   dataCodewords.begin() + static_cast<ptrdiff_t>(offset + static_cast<size_t>(blockDataLen)));
        offset += static_cast<size_t>(blockDataLen);

        std::vector<uint8_t> ec = rsComputeRemainder(block, rsGen, spec.ecCodewordsPerBlock);
        dataBlocks.push_back(std::move(block));
        ecBlocks.push_back(std::move(ec));
    }

    // 4. Чередование (interleaving) блоков данных и блоков коррекции ошибок
    std::vector<uint8_t> finalCodewords;
    finalCodewords.reserve(static_cast<size_t>(spec.totalCodewords));

    const int maxDataLen = (spec.numBlocksGroup2 > 0) ? spec.dataCwGroup2 : spec.dataCwGroup1;
    for (int i = 0; i < maxDataLen; ++i) {
        for (int b = 0; b < totalBlocks; ++b) {
            if (i < static_cast<int>(dataBlocks[static_cast<size_t>(b)].size())) {
                finalCodewords.push_back(dataBlocks[static_cast<size_t>(b)][static_cast<size_t>(i)]);
            }
        }
    }
    for (int i = 0; i < spec.ecCodewordsPerBlock; ++i) {
        for (int b = 0; b < totalBlocks; ++b) {
            finalCodewords.push_back(ecBlocks[static_cast<size_t>(b)][static_cast<size_t>(i)]);
        }
    }

    // 5. Размещение функциональных паттернов в матрице size × size
    const int size = 17 + 4 * version;
    std::vector<uint8_t> baseModules(static_cast<size_t>(size * size), 0U);
    std::vector<uint8_t> isFunction(static_cast<size_t>(size * size), 0U);

    // Timing patterns (строка 6 и столбец 6)
    for (int i = 0; i < size; ++i) {
        setFunctionModule(baseModules, isFunction, size, 6, i, (i % 2) == 0);
        setFunctionModule(baseModules, isFunction, size, i, 6, (i % 2) == 0);
    }

    // 3 поисковых узора (Finder patterns 7×7 + белые сепараторы 1 модуль)
    drawFinderWithSeparator(baseModules, isFunction, size, 0, 0);
    drawFinderWithSeparator(baseModules, isFunction, size, 0, size - 7);
    drawFinderWithSeparator(baseModules, isFunction, size, size - 7, 0);

    // Выравнивающие узоры (Alignment patterns) для версий >= 2
    const std::vector<int> centers = alignmentPatternCenters(version);
    const size_t nCenters = centers.size();
    for (size_t i = 0; i < nCenters; ++i) {
        for (size_t j = 0; j < nCenters; ++j) {
            const bool isFinderCorner =
                (i == 0U && j == 0U) ||
                (i == 0U && j + 1U == nCenters) ||
                (i + 1U == nCenters && j == 0U);
            if (isFinderCorner) continue;
            drawAlignmentPattern(baseModules, isFunction, size, centers[i], centers[j]);
        }
    }

    // Резервирование зон форматной информации (+ тёмный модуль) и версионной информации (V >= 7)
    drawFormatBits(baseModules, isFunction, size, encodeFormatBitsM(0));
    drawVersionBits(baseModules, isFunction, size, version);

    // 6. Зигзагообразное заполнение битами данных, EC и remainder-битами
    const size_t totalDataEcBits = finalCodewords.size() * 8U;
    size_t bitIndex = 0U;
    bool upward = true;

    for (int right = size - 1; right >= 1; right -= 2) {
        if (right == 6) {
            right = 5; // Пропуск вертикальной синхрополосы (столбец 6)
        }
        for (int step = 0; step < size; ++step) {
            const int row = upward ? (size - 1 - step) : step;
            for (int dx = 0; dx < 2; ++dx) {
                const int col = right - dx;
                const size_t idx = static_cast<size_t>(row * size + col);
                if (isFunction[idx] != 0U) continue;

                uint8_t bit = 0U;
                if (bitIndex < totalDataEcBits) {
                    const uint8_t cw = finalCodewords[bitIndex >> 3U];
                    bit = static_cast<uint8_t>((cw >> (7U - (bitIndex & 7U))) & 1U);
                }
                baseModules[idx] = bit;
                ++bitIndex;
            }
        }
        upward = !upward;
    }

    // 7. Перебор всех 8 масок ISO/IEC 18004 и выбор матрицы с минимальным штрафом
    int bestMask = 0;
    int bestPenalty = std::numeric_limits<int>::max();
    std::vector<uint8_t> bestModules;

    for (int mask = 0; mask < 8; ++mask) {
        std::vector<uint8_t> candidate = baseModules;
        for (int r = 0; r < size; ++r) {
            for (int c = 0; c < size; ++c) {
                const size_t idx = static_cast<size_t>(r * size + c);
                if (isFunction[idx] == 0U && applyMaskCondition(mask, r, c)) {
                    candidate[idx] ^= 1U;
                }
            }
        }
        drawFormatBits(candidate, isFunction, size, encodeFormatBitsM(mask));

        const int penalty = computePenaltyScore(candidate, size);
        if (penalty < bestPenalty) {
            bestPenalty = penalty;
            bestMask = mask;
            bestModules = std::move(candidate);
        }
    }

    QrMatrix result;
    result.version = version;
    result.size = size;
    result.maskPattern = bestMask;
    result.modules = std::move(bestModules);
    return result;
}

} // namespace Olkha
