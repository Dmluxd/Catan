#include "catan/tcp_server.hpp"

#include <cerrno>
#include <cstdlib>
#include <iostream>
#include <string>

namespace {
bool parseUnsigned(const char* text, unsigned long minimum, unsigned long maximum,
                   unsigned long& value) {
    if (!text || !*text) return false;
    char* end = nullptr;
    errno = 0;
    const auto parsed = std::strtoul(text, &end, 10);
    if (errno != 0 || end == text || *end != '\\0' ||
        parsed < minimum || parsed > maximum) return false;
    value = parsed;
    return true;
}
}

int main(int argc, char* argv[]) {
    if (argc > 4) {
        std::cerr << "Usage: catan-server [bind-address] [port] [players:3|4]\\n";
        return 2;
    }
    const std::string address = argc > 1 ? argv[1] : "127.0.0.1";
    unsigned long port = 45454;
    unsigned long players = 3;
    if ((argc > 2 && !parseUnsigned(argv[2], 1, 65535, port)) ||
        (argc > 3 && !parseUnsigned(argv[3], 3, 4, players))) {
        std::cerr << "Invalid port or player count.\\n";
        return 2;
    }

    try {
        catan::GameState game(static_cast<int>(players));
        catan::net::TcpServer server(game, address, static_cast<std::uint16_t>(port));
        return server.run();
    } catch (const std::exception& error) {
        std::cerr << "Server startup failed: " << error.what() << '\\n';
        return 1;
    }
}
