#pragma once
#ifdef _WIN32
#include <windows.h>
#include <string>

namespace aa {
struct AuthResult { bool authenticated = false; std::string email; bool signedOut = false; };
// Opens a native AutoAdvisor sign-in, registration, or signed-in account window. Passwords are never persisted.
AuthResult showAuthWindow(HWND owner, const std::wstring& dataDir, const std::string& currentEmail);
bool loadAuthSession(const std::wstring& dataDir, std::string& email);
void clearAuthSession(const std::wstring& dataDir);
}
#endif
