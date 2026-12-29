#pragma once

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0600
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <winsock2.h>
#include <ws2tcpip.h>
#include <string>
#include <cstdint>

#pragma comment(lib, "ws2_32.lib")

using namespace std;

enum class PACKET : uint8_t {
    NICK = 1,
    NICK_OK = 2,
    NICK_TAKEN = 3,
    JOIN = 4,
    LEAVE = 5,
    PUBLIC_MSG = 6,
    PRIVATE_MSG = 7,
    ERROR_MSG = 8,
    DISCONNECT = 9
};

constexpr unsigned short CHAT_PORT = 5555;

inline bool sendAll(SOCKET s, const char* data, int len) {
    int sent = 0;
    while (sent < len) {
        int n = send(s, data + sent, len - sent, 0);
        if (n <= 0) return false;
        sent += n;
    }
    return true;
}

inline bool recvAll(SOCKET s, char* data, int len) {
    int got = 0;
    while (got < len) {
        int n = recv(s, data + got, len - got, 0);
        if (n <= 0) return false;
        got += n;
    }
    return true;
}

inline bool sendPacket(SOCKET s, PACKET type, const string& payload = "") {
    char header[5];
    header[0] = static_cast<char>(type);
    uint32_t len = static_cast<uint32_t>(payload.size());
    header[1] = static_cast<char>((len >> 24) & 0xFF);
    header[2] = static_cast<char>((len >> 16) & 0xFF);
    header[3] = static_cast<char>((len >> 8) & 0xFF);
    header[4] = static_cast<char>(len & 0xFF);

    if (!sendAll(s, header, 5)) return false;
    if (len > 0 && !sendAll(s, payload.data(), static_cast<int>(len))) return false;
    return true;
}

inline bool recvPacket(SOCKET s, PACKET& type, string& payload) {
    char header[5];
    if (!recvAll(s, header, 5)) return false;

    type = static_cast<PACKET>(static_cast<uint8_t>(header[0]));
    uint32_t len =
        (static_cast<uint32_t>(static_cast<uint8_t>(header[1])) << 24) |
        (static_cast<uint32_t>(static_cast<uint8_t>(header[2])) << 16) |
        (static_cast<uint32_t>(static_cast<uint8_t>(header[3])) << 8) |
        static_cast<uint32_t>(static_cast<uint8_t>(header[4]));

    // Защита от некорректного или чрезмерно большого пакета.
    if (len > 1024 * 1024) return false;

    payload.resize(len);
    if (len > 0 && !recvAll(s, &payload[0], static_cast<int>(len))) return false;
    return true;
}

inline string joinFields(const string& a, const string& b) {
    return a + '\0' + b;
}

inline string joinFields(const string& a, const string& b, const string& c) {
    return a + '\0' + b + '\0' + c;
}

inline void splitFields(const string& s, string& a, string& b) {
    size_t pos = s.find('\0');
    if (pos == string::npos) {
        a = s;
        b.clear();
        return;
    }
    a = s.substr(0, pos);
    b = s.substr(pos + 1);
}

inline void splitFields(const string& s, string& a, string& b, string& c) {
    size_t p1 = s.find('\0');
    if (p1 == string::npos) {
        a = s;
        b.clear();
        c.clear();
        return;
    }

    size_t p2 = s.find('\0', p1 + 1);
    if (p2 == string::npos) {
        a = s.substr(0, p1);
        b = s.substr(p1 + 1);
        c.clear();
        return;
    }

    a = s.substr(0, p1);
    b = s.substr(p1 + 1, p2 - p1 - 1);
    c = s.substr(p2 + 1);
}
