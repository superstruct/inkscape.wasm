// SPDX-License-Identifier: GPL-2.0-or-later
//

#include "string-convert.h"

#include <codecvt>
#include <locale>
#include <string>
#include <glib/gunicode.h>

namespace Inkscape {

// std::wstring_convert is deprecated and will be removed in C++26,
// but it doesn't have a replacement yet in std library.

std::wstring utf8_to_wstring(const std::string& str) {
    std::wstring_convert<std::codecvt_utf8<wchar_t>> converter;
    return converter.from_bytes(str);
}

std::string wstring_to_utf8(const wchar_t* wstr) {
    std::wstring_convert<std::codecvt_utf8<wchar_t>> converter;
    return converter.to_bytes(wstr);
}

std::string wstring_to_utf8(const gunichar* wstr, unsigned int count) {
    auto result = g_ucs4_to_utf8(wstr, count, nullptr, nullptr, nullptr);
    std::string s(result ? result : "");
    free(result);
    return s;
}

std::string unicode_char_to_utf8(unsigned int unicode) {
    auto result = g_ucs4_to_utf8(&unicode, 1, nullptr, nullptr, nullptr);
    std::string s(result ? result : "");
    free(result);
    return s;
}

} // Inkscape
