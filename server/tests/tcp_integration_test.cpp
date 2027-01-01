#include "catan/tcp_server.hpp"

#include <cassert>
#include <chrono>
#include <string>
#include <thread>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace {
using catan::net::Socket;
#ifdef _WIN32
constexpr Socket Invalid = INVALID_SOCKET;
void closeClient(Socket socket) { if (socket != Invalid) closesocket(socket); }
#else
constexpr Socket Invalid = -1;
void closeClient(Socket socket) { if (socket != Invalid) ::close(socket); }
#endif

Socket connectClient(std::uint16_t port) {
    Socket socket = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    assert(socket != Invalid);
    sockaddr_in endpoint{};
    endpoint.sin_family = AF_INET;
    endpoint.sin_port = htons(port);
    assert(inet_pton(AF_INET, "127.0.0.1", &endpoint.sin_addr) == 1);
    for (int attempt = 0; attempt < 50; ++attempt) {
        if (::connect(socket, reinterpret_cast<sockaddr*>(&endpoint), sizeof(endpoint)) == 0)
            return socket;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    assert(false && "TCP client could not connect");
    return Invalid;
}

std::string readLine(Socket socket) {
    std::string line;
    char ch = 0;
    while (line.size() < 8192) {
#ifdef _WIN32
        const int count = ::recv(socket, &ch, 1, 0);
#else
        const auto count = ::recv(socket, &ch, 1, 0);
#endif
        assert(count == 1);
        if (ch == '\n') return line;
        if (ch != '\r') line += ch;
    }
    assert(false && "response line too long");
    return {};
}

void sendLine(Socket socket, const std::string& line) {
    const std::string payload = line + "\n";
    std::size_t sent = 0;
    while (sent < payload.size()) {
#ifdef _WIN32
        const int count = ::send(socket, payload.data() + sent,
                                 static_cast<int>(payload.size() - sent), 0);
#else
        const auto count = ::send(socket, payload.data() + sent, payload.size() - sent, 0);
#endif
        assert(count > 0);
        sent += static_cast<std::size_t>(count);
    }
}
}

int main() {
    catan::GameState game(3, 2027);
    catan::net::TcpServer server(game, "127.0.0.1", 0);
    assert(server.start());
    assert(server.boundPort() != 0);

    const Socket first = connectClient(server.boundPort());
    const Socket second = connectClient(server.boundPort());
    const Socket third = connectClient(server.boundPort());
    assert(readLine(first).find("\"type\":\"connected\"") != std::string::npos);
    assert(readLine(second).find("\"type\":\"connected\"") != std::string::npos);
    assert(readLine(third).find("\"type\":\"connected\"") != std::string::npos);

    sendLine(first, R"({"action":"join","name":"Alice"})");
    sendLine(second, R"({"action":"join","name":"Bob"})");
    sendLine(third, R"({"action":"join","name":"Carol"})");
    assert(readLine(first).find("\"playerId\":0") != std::string::npos);
    assert(readLine(second).find("\"playerId\":1") != std::string::npos);
    assert(readLine(third).find("\"playerId\":2") != std::string::npos);

    sendLine(first, R"({"action":"state"})");
    const auto state = readLine(first);
    assert(state.find("\"phase\":\"lobby\"") != std::string::npos);
    assert(state.find("\"name\":\"Carol\"") != std::string::npos);

    sendLine(second, R"({"action":"join","name":"Again"})");
    assert(readLine(second).find("session_already_joined") != std::string::npos);

    sendLine(first, R"({"action":"start_setup"})");
    assert(readLine(first).find("\"ok\":true") != std::string::npos);
    sendLine(third, R"({"action":"state"})");
    assert(readLine(third).find("\"phase\":\"setup\"") != std::string::npos);

    sendLine(second, R"({"action":"build_road","edgeId":0})");
    assert(readLine(second).find("unknown_or_unsupported_action") != std::string::npos);

    server.stop();
    closeClient(first);
    closeClient(second);
    closeClient(third);
    return 0;
}
