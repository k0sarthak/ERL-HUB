#pragma once
// Manipulators.h - custom stream manipulators for tabular reports (UNIT IV). Header-only, complete.
// Usage:  os << Fmt::col(12) << "Cargo" << Fmt::col(8) << 40 << '\n' << Fmt::tableLine;
#include <iomanip>
#include <ostream>
#include <string>

namespace ReliefOps::Fmt {

// Plain manipulators (function form, like std::endl)
inline std::ostream& fixed1(std::ostream& os)    { return os << std::fixed << std::setprecision(1); }
inline std::ostream& fixed2(std::ostream& os)    { return os << std::fixed << std::setprecision(2); }
inline std::ostream& tableLine(std::ostream& os) { return os << std::string(78, '-') << '\n'; }
inline std::ostream& tableDouble(std::ostream& os) { return os << std::string(78, '=') << '\n'; }

// Parameterised manipulators (class form): left-aligned and right-aligned columns.
class col {
public:
    explicit col(int width) : width_(width) {}
    friend std::ostream& operator<<(std::ostream& os, const col& c) { return os << std::left << std::setw(c.width_); }
private:
    int width_;
};
class rcol {
public:
    explicit rcol(int width) : width_(width) {}
    friend std::ostream& operator<<(std::ostream& os, const rcol& c) { return os << std::right << std::setw(c.width_); }
private:
    int width_;
};

// Section banner:  os << Fmt::title("INVENTORY");
class title {
public:
    explicit title(std::string text) : text_(std::move(text)) {}
    friend std::ostream& operator<<(std::ostream& os, const title& t) {
        return os << '\n' << tableDouble << "  " << t.text_ << '\n' << tableDouble;
    }
private:
    std::string text_;
};

}  // namespace ReliefOps::Fmt
