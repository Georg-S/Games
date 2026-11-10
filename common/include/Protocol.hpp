#pragma once

// Placeholder for the shared client/server protocol.
// Intentionally Qt-free: this header must compile without any Qt headers,
// so that the server (and any non-Qt consumer) can use it.
namespace Games
{
inline constexpr int kProtocolVersion = 1;
} // namespace Games
