# Games

A C++17 multiplayer board-game suite with a **Qt 6** desktop client (`GamesClient`) and a lightweight, **Qt-free authoritative server** (`GamesServer`) designed to run on Linux / Raspberry Pi or Windows over a single TLS-encrypted TCP connection.

## Features

- **Games & Modes**
  - **Tic-Tac-Toe** (Classic, with optimal Minimax AI)
  - **Connect Four** (Classic, with Easy / Normal / Hard NegaMax AI)
  - **Chess**
    - **Normal** (standard rules, Easy / Normal / Hard bitboard AI)
    - **Swap** (standard rules + swap any two of your own pieces as a move)
    - **Trap** (secretly place 3 bombs on your pieces before play; capturing a bombed piece destroys both)
    - **Fog of War** (1-square visibility radius around your pieces; capture the enemy king to win)
    - **Fog of War (Move Vision)** (visibility of your own pieces and all squares they can legally move to; capture the enemy king to win)
    - **Blindfold** (pieces hidden, illegal moves rejected, last move displayed, mutual board-peek request until next ply)
    - **Blindfold (Forgiving)** (pieces hidden, illegal moves discarded & pass the turn, check ignored, capture the enemy king to win, mutual board-peek request)
- **Multiplayer & Lobby**
  - Server browser showing open, active, and finished rooms (create, join, spectate, leave)
  - Separate game window per room (participate in multiple rooms concurrently)
  - In-game **Draw offers**, **Takeback requests**, **Resign**, and **Rematch** (with automatic seat swap)
  - **Spectators** with live perspective switching (`All / Omniscient`, `Player 1`, `Player 2`)
  - **Chess Clock** with presets (`1+0`, `3+2`, `5+0`, `10+5`) and custom time controls, Fischer increment, and takeback clock restoration
  - **Reconnect grace period** with configurable forfeit timeout (`disconnect_forfeit_seconds`)
- **Accounts & Statistics**
  - Username + password registration/login (salted PBKDF2-HMAC-SHA256 via OpenSSL), password change, and single-session enforcement
  - Persistent **Overall** (per game, mode, Human vs. AI) and **Head-to-Head** (per opponent, game, mode) statistics
- **Client UI**
  - Light and Dark themes, custom `QPainter` board views, Windows GUI subsystem (no console window)

## Architecture

| Directory | Description | Qt dependency |
| :--- | :--- | :---: |
| `GameCore/` | Authoritative game rules, perspective-filtered views, and AI engines | No |
| `common/` | Binary protocol messages (`Protocol`) and shared utilities (`CommonUtility`) | No |
| `Networking/` | TLS TCP client/server submodule (Boost.Asio + OpenSSL) + vendored `doctest` | No |
| `server/` | `GamesServer` executable, accounts, lobby/room manager, bot worker pool, stats | No |
| `client/` | `GamesClient` Qt 6 Widgets desktop application | Yes |
| `tools/` | Cross-platform build/deploy scripts and local multi-client test launcher | — |

## Prerequisites

- **C++17** compiler (MSVC 2022, GCC, or Clang)
- **CMake ≥ 3.21**
- **Boost.Asio** headers (`BOOST_ROOT` or system Boost)
- **OpenSSL 3.0+** (`OPENSSL_ROOT_DIR` or system OpenSSL)
- **Qt 6** (`Core`, `Widgets`, `Multimedia`) — *only required when building `GamesClient`; set `-DGAMES_BUILD_CLIENT=OFF` on headless servers / Raspberry Pi*

## TLS Certificates

Connections require a CA certificate (`config/ca.crt`) on the client and a server certificate + private key (`config/server.crt`, `config/server.key`) on the server.

Generate a self-signed certificate pair using the helper script in `Networking/tools/`:

```powershell
# Windows (include your server's IP or DNS name as SAN)
.\Networking\tools\generate_certificates.ps1
```

```bash
# Linux / Raspberry Pi
./Networking/tools/generate_certificates.sh
```

Place `ca.crt`, `server.crt`, and `server.key` in `config/` (never commit `*.key` or personal `*.crt` files).

## Building & Deploying

### Quick Deploy Scripts (`tools/`)

The deploy scripts build and package self-contained `GamesClient` and `GamesServer` folders under `build/deploy/<Config>/`:

```powershell
# Windows (defaults to Release; pass -Config Debug for Debug)
.\tools\deploy_client.ps1
.\tools\deploy_server.ps1
```

```bash
# Linux / Raspberry Pi (server build disables Qt completely)
chmod +x tools/deploy_server.sh tools/deploy_client.sh
./tools/deploy_server.sh
./tools/deploy_client.sh
```

### Manual CMake Build

```bash
git clone --recursive <repo-url>
cd Games

# Full build (Client + Server + Tests)
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel

# Server-only build (no Qt required, ideal for Raspberry Pi)
cmake -S . -B build-server -DCMAKE_BUILD_TYPE=Release -DGAMES_BUILD_CLIENT=OFF -DGAMES_BUILD_TESTS=OFF
cmake --build build-server --target GamesServer --parallel
```

## Server Configuration

`config/server.ini` is loaded from `<server-exe-dir>/config/server.ini` (and created with defaults if missing):

```ini
# GamesServer configuration
[Server]
ip = ::
port = 50000
disconnect_forfeit_seconds = 60
```

- Use `ip = ::` to listen on all IPv4 and IPv6 interfaces (or `0.0.0.0` for IPv4 only, `127.0.0.1` for local testing).
- Copy `server.key` manually into `<deployed-server>/config/server.key` — CMake intentionally never installs private keys.
- User accounts and statistics are stored in `<server-exe-dir>/data/` (`users.dat`, `stats.dat`).

## Running Tests

Unit tests use [doctest](https://github.com/doctest/doctest) and cover `Networking`, `GameCore`, `Protocol`, and `Server`:

```bash
ctest --test-dir build -C Debug --output-on-failure
```

For quick local two-client testing on Windows, run:

```powershell
.\tools\launch_test_session.ps1
```

## License

This project is licensed under the [MIT License](LICENSE).
