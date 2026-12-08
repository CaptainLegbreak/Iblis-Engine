// The game's wide text in the engine's own C++ (docs/LINUX.md): 2-byte UTF-16, the game's wchar_t. On Windows that
// is wchar_t. On Linux the game is built with -fshort-wchar, which makes the game's wchar_t 2 bytes, but the C++
// library's std::wstring code (and wcslen and the like) was built for its 4-byte wchar_t: there the engine keeps
// the game's text in char16_t strings, which the library's headers handle themselves, and hands the game
// wchar_t pointers.
#pragma once
#include <string>

#ifdef _WIN32
typedef std::wstring IblisWideString;
#else
typedef std::u16string IblisWideString;
#endif

// The game's text, as a string and back
inline IblisWideString IblisWide(const wchar_t* pText)
{
    return IblisWideString(reinterpret_cast<const IblisWideString::value_type*>(pText));
}
inline const wchar_t* IblisWidePtr(const IblisWideString& s)
{
    return reinterpret_cast<const wchar_t*>(s.c_str());
}
