#include "linux/LinuxTextConverter.h"

#include "linux/LinuxUtf8.h"

#if defined(ZZHUYIN_HAS_OPENCC)
#include <opencc/opencc.h>
#elif defined(ZZHUYIN_HAS_ICU)
#include <unicode/utypes.h>
#include <unicode/utrans.h>
#include <vector>
#endif

namespace zzhuyin::linux_ibus {

#if defined(ZZHUYIN_HAS_OPENCC)

struct LinuxTextConverter::Impl {
    opencc_t handle = reinterpret_cast<opencc_t>(-1);

    Impl() : handle(opencc_open("t2s.json")) {}
    ~Impl() {
        if (IsValid()) {
            opencc_close(handle);
        }
    }

    bool IsValid() const {
        return handle != nullptr && handle != reinterpret_cast<opencc_t>(-1);
    }

    std::string Convert(std::string_view utf8) const {
        if (!IsValid() || utf8.empty()) {
            return std::string(utf8);
        }
        char* converted = opencc_convert_utf8(handle, utf8.data(), utf8.size());
        if (!converted) {
            return std::string(utf8);
        }
        std::string out(converted);
        opencc_convert_utf8_free(converted);
        return out;
    }
};

#elif defined(ZZHUYIN_HAS_ICU)

struct LinuxTextConverter::Impl {
    UTransliterator* handle = nullptr;

    Impl() {
        UErrorCode status = U_ZERO_ERROR;
        handle = utrans_openU(
            u"Traditional-Simplified", -1, UTRANS_FORWARD, nullptr, 0, nullptr, &status);
        if (U_FAILURE(status)) {
            if (handle != nullptr) {
                utrans_close(handle);
                handle = nullptr;
            }
        }
    }

    ~Impl() {
        if (handle != nullptr) {
            utrans_close(handle);
        }
    }

    bool IsValid() const { return handle != nullptr; }

    std::string Convert(std::string_view utf8) const {
        if (!IsValid() || utf8.empty()) {
            return std::string(utf8);
        }
        const std::u16string u16 = Utf8ToU16(utf8);
        if (u16.empty()) {
            return {};
        }

        const int32_t capacity = static_cast<int32_t>(u16.size() * 2 + 16);
        std::vector<UChar> buf(static_cast<size_t>(capacity));
        for (size_t i = 0; i < u16.size(); ++i) {
            buf[i] = static_cast<UChar>(u16[i]);
        }

        int32_t text_len = static_cast<int32_t>(u16.size());
        int32_t limit = text_len;
        UErrorCode status = U_ZERO_ERROR;
        utrans_transUChars(handle, buf.data(), &text_len, capacity, 0, &limit, &status);
        if (status == U_BUFFER_OVERFLOW_ERROR) {
            const int32_t grown = text_len + 16;
            buf.assign(static_cast<size_t>(grown), 0);
            for (size_t i = 0; i < u16.size(); ++i) {
                buf[i] = static_cast<UChar>(u16[i]);
            }
            text_len = static_cast<int32_t>(u16.size());
            limit = text_len;
            status = U_ZERO_ERROR;
            utrans_transUChars(handle, buf.data(), &text_len, grown, 0, &limit, &status);
        }
        if (U_FAILURE(status) || text_len < 0) {
            return std::string(utf8);
        }

        std::u16string converted_u16;
        converted_u16.reserve(static_cast<size_t>(text_len));
        for (int32_t i = 0; i < text_len; ++i) {
            converted_u16.push_back(static_cast<char16_t>(buf[static_cast<size_t>(i)]));
        }
        return U16ToUtf8(converted_u16);
    }
};

#else

struct LinuxTextConverter::Impl {
    bool IsValid() const { return false; }
    std::string Convert(std::string_view utf8) const { return std::string(utf8); }
};

#endif

LinuxTextConverter::LinuxTextConverter() : impl_(std::make_unique<Impl>()) {}
LinuxTextConverter::~LinuxTextConverter() = default;
LinuxTextConverter::LinuxTextConverter(LinuxTextConverter&& other) noexcept = default;
LinuxTextConverter& LinuxTextConverter::operator=(LinuxTextConverter&& other) noexcept = default;

bool LinuxTextConverter::IsAvailable() const {
    return impl_ && impl_->IsValid();
}

std::string LinuxTextConverter::ToSimplifiedUtf8(std::string_view utf8) const {
    if (!impl_ || utf8.empty()) {
        return std::string(utf8);
    }
    return impl_->Convert(utf8);
}

} // namespace zzhuyin::linux_ibus
