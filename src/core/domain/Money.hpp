#ifndef OLKHA_CORE_DOMAIN_MONEY_HPP
#define OLKHA_CORE_DOMAIN_MONEY_HPP

#include <QString>
#include <QtGlobal>
#include <algorithm>
#include <cmath>
#include <compare>

namespace Olkha {

class Money {
public:
    static constexpr double MAX_SAFE_MAJOR = 9'000'000'000.0;

    constexpr Money() noexcept = default;
    constexpr explicit Money(qint64 minorUnits) noexcept : minor_(minorUnits) {}

    [[nodiscard]] static constexpr Money fromMinor(qint64 minorUnits) noexcept {
        return Money(minorUnits);
    }

    [[nodiscard]] static Money fromMajor(double majorAmount) noexcept {
        if (!std::isfinite(majorAmount)) {
            return Money(0);
        }
        const double clamped = std::clamp(majorAmount, -MAX_SAFE_MAJOR, MAX_SAFE_MAJOR);
        return Money(static_cast<qint64>(std::llround(clamped * 100.0)));
    }

    [[nodiscard]] static QString defaultCurrency() {
        return mutableDefaultCurrency();
    }

    static void setDefaultCurrency(const QString& currencyCode) {
        const QString trimmed = currencyCode.trimmed().toUpper();
        if (!trimmed.isEmpty()) {
            mutableDefaultCurrency() = trimmed;
        }
    }

    [[nodiscard]] constexpr qint64 minor() const noexcept { return minor_; }
    [[nodiscard]] constexpr double toMajor() const noexcept { return static_cast<double>(minor_) / 100.0; }
    [[nodiscard]] constexpr bool isZero() const noexcept { return minor_ == 0; }
    [[nodiscard]] constexpr bool isPositive() const noexcept { return minor_ > 0; }

    [[nodiscard]] Money withDiscountPercent(int discountPercent) const noexcept {
        if (discountPercent <= 0) return *this;
        if (discountPercent >= 100) return Money(0);
        const qint64 factor = 100 - discountPercent;
        const qint64 scaled = minor_ * factor;
        const qint64 discounted = (scaled >= 0) ? ((scaled + 50) / 100) : ((scaled - 50) / 100);
        return Money(discounted);
    }

    [[nodiscard]] QString format(bool includeCurrency = true,
                                 const QString& currencyOverride = QString{}) const {
        const bool neg = minor_ < 0;
        const quint64 absMinor = neg
            ? static_cast<quint64>(-(minor_ + 1)) + 1ULL
            : static_cast<quint64>(minor_);
        const quint64 majorPart = absMinor / 100ULL;
        const quint64 fracPart = absMinor % 100ULL;
        const QString numStr = QString("%1%2.%3")
            .arg(neg ? QStringLiteral("-") : QString{})
            .arg(majorPart)
            .arg(fracPart, 2, 10, QChar('0'));
        if (!includeCurrency) {
            return numStr;
        }
        const QString code = currencyOverride.trimmed().isEmpty()
            ? defaultCurrency()
            : currencyOverride.trimmed();
        return QString("%1 %2").arg(numStr, code);
    }

    constexpr Money operator+(Money other) const noexcept { return Money(minor_ + other.minor_); }
    constexpr Money operator-(Money other) const noexcept { return Money(minor_ - other.minor_); }
    constexpr Money operator*(qint64 qty) const noexcept { return Money(minor_ * qty); }

    constexpr Money& operator+=(Money other) noexcept {
        minor_ += other.minor_;
        return *this;
    }

    constexpr Money& operator-=(Money other) noexcept {
        minor_ -= other.minor_;
        return *this;
    }

    constexpr auto operator<=>(const Money&) const noexcept = default;

private:
    static QString& mutableDefaultCurrency() {
        static QString currency = QStringLiteral("BYN");
        return currency;
    }

    qint64 minor_ = 0;
};

} // namespace Olkha

#endif // OLKHA_CORE_DOMAIN_MONEY_HPP
