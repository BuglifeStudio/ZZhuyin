#pragma once

#include <memory>
#include <string>
#include <string_view>

namespace zzhuyin::linux_ibus {

// Converts Traditional Chinese UTF-8 text to Simplified Chinese using OpenCC
// (t2s.json) or optional ICU transliteration, falling back to pass-through
// when neither backend is compiled in.
class LinuxTextConverter {
public:
    LinuxTextConverter();
    ~LinuxTextConverter();

    LinuxTextConverter(const LinuxTextConverter&) = delete;
    LinuxTextConverter& operator=(const LinuxTextConverter&) = delete;
    LinuxTextConverter(LinuxTextConverter&& other) noexcept;
    LinuxTextConverter& operator=(LinuxTextConverter&& other) noexcept;

    bool IsAvailable() const;
    std::string ToSimplifiedUtf8(std::string_view utf8) const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace zzhuyin::linux_ibus
