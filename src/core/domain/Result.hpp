#ifndef OLKHA_CORE_DOMAIN_RESULT_HPP
#define OLKHA_CORE_DOMAIN_RESULT_HPP

#include <QString>
#include <utility>
#include <variant>

namespace Olkha {

template <typename T>
class Result {
public:
    static Result ok(T value) {
        return Result(OkTag{}, std::move(value));
    }

    static Result err(QString errorMsg) {
        return Result(ErrTag{}, std::move(errorMsg));
    }

    [[nodiscard]] bool isOk() const noexcept { return ok_; }
    [[nodiscard]] explicit operator bool() const noexcept { return ok_; }

    [[nodiscard]] const T& value() const& { return std::get<0>(data_); }
    [[nodiscard]] T& value() & { return std::get<0>(data_); }
    [[nodiscard]] T value() && { return std::get<0>(std::move(data_)); }

    [[nodiscard]] const QString& error() const noexcept {
        static const QString empty;
        return ok_ ? empty : std::get<1>(data_);
    }

private:
    struct OkTag {};
    struct ErrTag {};

    explicit Result(OkTag, T val) : data_(std::in_place_index<0>, std::move(val)), ok_(true) {}
    explicit Result(ErrTag, QString err) : data_(std::in_place_index<1>, std::move(err)), ok_(false) {}

    std::variant<T, QString> data_;
    bool ok_ = false;
};

template <>
class Result<void> {
public:
    static Result ok() {
        return Result(true, QString{});
    }

    static Result err(QString errorMsg) {
        return Result(false, std::move(errorMsg));
    }

    [[nodiscard]] bool isOk() const noexcept { return ok_; }
    [[nodiscard]] explicit operator bool() const noexcept { return ok_; }
    [[nodiscard]] const QString& error() const noexcept { return error_; }

private:
    Result(bool ok, QString err) : ok_(ok), error_(std::move(err)) {}
    bool ok_ = false;
    QString error_;
};

using StatusResult = Result<void>;

} // namespace Olkha

#endif // OLKHA_CORE_DOMAIN_RESULT_HPP
