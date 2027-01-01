#pragma once

#include "catan/data_structures.hpp"
#include "catan/game_model.hpp"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace catan::net {

#ifdef _WIN32
using Socket = SOCKET;
inline constexpr Socket InvalidSocket = INVALID_SOCKET;
inline void closeSocket(Socket s) { if (s != InvalidSocket) closesocket(s); }
#else
using Socket = int;
inline constexpr Socket InvalidSocket = -1;
inline void closeSocket(Socket s) { if (s != InvalidSocket) ::close(s); }
#endif

struct ClientSession {
    std::uint64_t id{0};
    std::atomic<Socket> socket{InvalidSocket};
    std::mutex sendMutex;
    std::atomic<bool> closed{false};
    int playerId{-1};

    void sendLine(const std::string& line) {
        std::lock_guard<std::mutex> lock(sendMutex);
        if (closed.load()) return;
        std::string payload = line + "\n";
        std::size_t sent = 0;
        while (sent < payload.size()) {
#ifdef _WIN32
            const int count = ::send(socket.load(), payload.data() + sent,
                                     static_cast<int>(payload.size() - sent), 0);
#else
            const auto count = ::send(socket, payload.data() + sent, payload.size() - sent, MSG_NOSIGNAL);
#endif
            if (count <= 0) { closed.store(true); return; }
            sent += static_cast<std::size_t>(count);
        }
    }

    void close() {
        std::lock_guard<std::mutex> lock(sendMutex);
        closed.store(true);
        const Socket current = socket.exchange(InvalidSocket);
        if (current != InvalidSocket) {
#ifdef _WIN32
            shutdown(current, SD_BOTH);
#else
            shutdown(current, SHUT_RDWR);
#endif
            closeSocket(current);
        }
    }
};

struct Request {
    std::shared_ptr<ClientSession> session;
    std::string json;
};

inline std::string jsonEscape(const std::string& value) {
    std::string out;
    for (unsigned char ch : value) {
        switch (ch) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (ch < 0x20) out += '?';
                else out += static_cast<char>(ch);
        }
    }
    return out;
}

// Reads a JSON string field and handles the standard one-byte escapes.
// Raw UTF-8 bytes are preserved; Unicode escapes are deliberately rejected for now.
inline bool jsonStringField(const std::string& json, const std::string& key, std::string& value) {
    const std::string needle = "\"" + key + "\"";
    auto pos = json.find(needle);
    if (pos == std::string::npos) return false;
    pos = json.find(':', pos + needle.size());
    if (pos == std::string::npos) return false;
    ++pos;
    while (pos < json.size() && (json[pos] == ' ' || json[pos] == '\t')) ++pos;
    if (pos >= json.size() || json[pos++] != '"') return false;
    value.clear();
    while (pos < json.size()) {
        const char ch = json[pos++];
        if (ch == '"') return true;
        if (static_cast<unsigned char>(ch) < 0x20) return false;
        if (ch != '\\') { value += ch; continue; }
        if (pos >= json.size()) return false;
        const char escaped = json[pos++];
        switch (escaped) {
            case '"': value += '"'; break;
            case '\\': value += '\\'; break;
            case '/': value += '/'; break;
            case 'b': value += '\b'; break;
            case 'f': value += '\f'; break;
            case 'n': value += '\n'; break;
            case 'r': value += '\r'; break;
            case 't': value += '\t'; break;
            default: return false;
        }
    }
    return false;
}

inline bool validJsonEnvelope(const std::string& json) {
    return !json.empty() && json.front() == '{' && json.back() == '}';
}

class TcpServer {
public:
    TcpServer(GameState& game, std::string address, std::uint16_t port)
        : game_(game), address_(std::move(address)), port_(port) {}

    TcpServer(const TcpServer&) = delete;
    TcpServer& operator=(const TcpServer&) = delete;

    // Newline-delimited UTF-8 JSON. Requests are serialized by one dispatcher.
    // start()/stop() provide a deterministic lifecycle for applications and tests.
    bool start() {
        bool expected = false;
        if (!running_.compare_exchange_strong(expected, true)) return false;
#ifdef _WIN32
        if (WSAStartup(MAKEWORD(2, 2), &winsockData_) != 0) {
            running_.store(false);
            return false;
        }
        winsockStarted_ = true;
#endif
        const Socket createdListener = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        listener_.store(createdListener);
        if (createdListener == InvalidSocket) { cleanupPlatform(); running_.store(false); return false; }
        int reuse = 1;
        setsockopt(createdListener, SOL_SOCKET, SO_REUSEADDR,
#ifdef _WIN32
                   reinterpret_cast<const char*>(&reuse),
#else
                   &reuse,
#endif
                   sizeof(reuse));
        sockaddr_in endpoint{};
        endpoint.sin_family = AF_INET;
        endpoint.sin_port = htons(port_);
        if (inet_pton(AF_INET, address_.c_str(), &endpoint.sin_addr) != 1 ||
            ::bind(createdListener, reinterpret_cast<sockaddr*>(&endpoint), sizeof(endpoint)) != 0 ||
            ::listen(createdListener, 16) != 0) {
            closeSocket(listener_.exchange(InvalidSocket));
            cleanupPlatform(); running_.store(false); return false;
        }
#ifdef _WIN32
        int length = sizeof(endpoint);
#else
        socklen_t length = sizeof(endpoint);
#endif
        if (getsockname(createdListener, reinterpret_cast<sockaddr*>(&endpoint), &length) == 0)
            boundPort_.store(ntohs(endpoint.sin_port));
        dispatcherThread_ = std::thread([this] { dispatchLoop(); });
        acceptThread_ = std::thread([this] { acceptLoop(); });
        return true;
    }

    void stop() {
        if (!running_.exchange(false)) return;
        const Socket listeningSocket = listener_.exchange(InvalidSocket);
        if (listeningSocket != InvalidSocket) {
#ifdef _WIN32
            shutdown(listeningSocket, SD_BOTH);
#else
            shutdown(listeningSocket, SHUT_RDWR);
#endif
            closeSocket(listeningSocket);
        }
        {
            std::lock_guard<std::mutex> lock(sessionsMutex_);
            for (const auto& session : sessions_) session->close();
        }
        queueReady_.notify_all();
        if (acceptThread_.joinable()) acceptThread_.join();
        for (auto& thread : receiverThreads_) if (thread.joinable()) thread.join();
        queueReady_.notify_all();
        if (dispatcherThread_.joinable()) dispatcherThread_.join();
        cleanupPlatform();
    }

    int run() {
        if (!start()) {
            std::cerr << "Unable to start TCP server on " << address_ << ':' << port_ << ".\n";
            return 1;
        }
        std::cout << "Catan TCP server listening on " << address_ << ':' << boundPort_.load() << "\n";
        if (acceptThread_.joinable()) acceptThread_.join();
        stop();
        return 0;
    }

    std::uint16_t boundPort() const { return boundPort_.load(); }

    ~TcpServer() { stop(); }

private:
    GameState& game_;
    std::atomic<bool> running_{false};
    std::atomic<Socket> listener_{InvalidSocket};
    std::atomic<std::uint16_t> boundPort_{0};
    std::thread acceptThread_;
    std::thread dispatcherThread_;
    std::vector<std::thread> receiverThreads_;
    std::vector<std::shared_ptr<ClientSession>> sessions_;
    std::mutex sessionsMutex_;
#ifdef _WIN32
    WSADATA winsockData_{};
    bool winsockStarted_{false};
#endif

    void cleanupPlatform() {
#ifdef _WIN32
        if (winsockStarted_) { WSACleanup(); winsockStarted_ = false; }
#endif
    }

    void acceptLoop() {
        while (running_.load()) {
            sockaddr_in peer{};
#ifdef _WIN32
            int peerLength = sizeof(peer);
#else
            socklen_t peerLength = sizeof(peer);
#endif
            Socket client = ::accept(listener_.load(), reinterpret_cast<sockaddr*>(&peer), &peerLength);
            if (client == InvalidSocket) {
                if (!running_.load()) break;
                continue;
            }
            auto session = std::make_shared<ClientSession>();
            session->id = nextSessionId_.fetch_add(1);
            session->socket.store(client);
            session->sendLine("{\\"ok\\":true,\\"type\\":\\"connected\\",\\"sessionId\\":" +
                              std::to_string(session->id) + "}");
            std::lock_guard<std::mutex> lock(sessionsMutex_);
            sessions_.push_back(session);
            receiverThreads_.emplace_back([this, session] { receiveLoop(session); });
        }
    }
    std::string address_;
    std::uint16_t port_;
    std::atomic<std::uint64_t> nextSessionId_{1};
    ds::CircularQueue<Request> requests_;
    std::mutex queueMutex_;
    std::condition_variable queueReady_;
    std::mutex gameMutex_;

    bool enqueue(Request request) {
        {
            std::lock_guard<std::mutex> lock(queueMutex_);
            if (requests_.size() >= 1024) return false;
            requests_.enqueue(std::move(request));
        }
        queueReady_.notify_one();
        return true;
    }

    void receiveLoop(const std::shared_ptr<ClientSession>& session) {
        std::string buffer;
        char chunk[2048];
        while (!session->closed.load()) {
#ifdef _WIN32
            const int count = ::recv(session->socket.load(), chunk, sizeof(chunk), 0);
#else
            const auto count = ::recv(session->socket, chunk, sizeof(chunk), 0);
#endif
            if (count <= 0) break;
            buffer.append(chunk, static_cast<std::size_t>(count));
            if (buffer.size() > 65536) {
                session->sendLine("{\"ok\":false,\"error\":\"request_buffer_limit_exceeded\"}");
                break;
            }
            std::size_t newline;
            while ((newline = buffer.find('\n')) != std::string::npos) {
                std::string line = buffer.substr(0, newline);
                buffer.erase(0, newline + 1);
                if (!line.empty() && line.back() == '\r') line.pop_back();
                if (line.empty()) continue;
                if (line.size() > 8192) {
                    session->sendLine("{\"ok\":false,\"error\":\"request_too_large\"}");
                    continue;
                }
                if (!enqueue({session, std::move(line)})) {
                    session->sendLine("{\"ok\":false,\"error\":\"server_busy_retry_later\"}");
                }
            }
        }
        session->close();
    }

    void dispatchLoop() {
        for (;;) {
            Request request;
            {
                std::unique_lock<std::mutex> lock(queueMutex_);
                queueReady_.wait(lock, [this] { return !running_.load() || !requests_.empty(); });
                if (requests_.empty() && !running_.load()) return;
                if (requests_.empty()) continue;
                request = requests_.dequeue();
            }
            if (!request.session || request.session->closed.load()) continue;
            process(request);
        }
    }

    void process(const Request& request) {
        const auto& session = request.session;
        if (!validJsonEnvelope(request.json)) {
            session->sendLine("{\"ok\":false,\"error\":\"invalid_json_object\"}");
            return;
        }
        std::string action;
        if (!jsonStringField(request.json, "action", action)) {
            session->sendLine("{\"ok\":false,\"error\":\"missing_or_invalid_action\"}");
            return;
        }
        std::lock_guard<std::mutex> gameLock(gameMutex_);
        if (action == "join") {
            std::string name;
            if (session->playerId >= 0) {
                session->sendLine("{\"ok\":false,\"error\":\"session_already_joined\"}");
                return;
            }
            if (!jsonStringField(request.json, "name", name) || name.empty() || name.size() > 64) {
                session->sendLine("{\"ok\":false,\"error\":\"invalid_player_name\"}");
                return;
            }
            int seat = -1;
            for (int id = 0; id < game_.playerCount(); ++id) {
                try { (void)game_.player(id); }
                catch (const std::out_of_range&) { seat = id; break; }
            }
            if (seat < 0 || !game_.addPlayer(seat, name)) {
                session->sendLine("{\"ok\":false,\"error\":\"lobby_full_or_name_unavailable\"}");
                return;
            }
            session->playerId = seat;
            session->sendLine("{\"ok\":true,\"action\":\"join\",\"playerId\":" +
                              std::to_string(seat) + ",\"stateVersion\":" +
                              std::to_string(game_.stateVersion()) + "}");
            return;
        }
        if (action == "state") {
            std::ostringstream out;
            out << "{\"ok\":true,\"action\":\"state\",\"stateVersion\":"
                << game_.stateVersion() << ",\"phase\":\"" << phaseName(game_.phase())
                << "\",\"currentPlayerId\":" << game_.currentPlayerId() << ",\"players\":[";
            for (int id = 0; id < game_.playerCount(); ++id) {
                if (id) out << ',';
                try {
                    const Player& player = game_.player(id);
                    out << "{\"id\":" << id << ",\"name\":\"" << jsonEscape(player.name)
                        << "\",\"victoryPoints\":" << player.victoryPoints << '}';
                } catch (const std::out_of_range&) {
                    out << "null";
                }
            }
            out << "]}";
            session->sendLine(out.str());
            return;
        }
        if (action == "start_setup") {
            if (session->playerId != 0 || !game_.allPlayersJoined() || !game_.startSetup()) {
                session->sendLine("{\"ok\":false,\"error\":\"start_setup_not_allowed\"}");
                return;
            }
            session->sendLine("{\"ok\":true,\"stateVersion\":" +
                              std::to_string(game_.stateVersion()) + "}");
            return;
        }
        session->sendLine("{\"ok\":false,\"error\":\"unknown_or_unsupported_action\"}");
    }

    static const char* phaseName(GamePhase phase) {
        switch (phase) {
            case GamePhase::Lobby: return "lobby";
            case GamePhase::Setup: return "setup";
            case GamePhase::Playing: return "playing";
            case GamePhase::Finished: return "finished";
        }
        return "unknown";
    }
};

} // namespace catan::net
