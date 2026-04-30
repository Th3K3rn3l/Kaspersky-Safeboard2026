#pragma once

#include <WinSock2.h>
#include <WS2tcpip.h>
#include <windows.h>


class WsaGuard {
public:
    WsaGuard() { result = WSAStartup(MAKEWORD(2, 2), &wsadata); }
    ~WsaGuard() { if (result == 0) WSACleanup(); }
    bool isSuccess() const { return result == 0; }
    int getError() const { return result; }
private:
    int result;
    WSADATA wsadata;
};

class SocketGuard {
public:
    SocketGuard(SOCKET s = INVALID_SOCKET) : sock(s) {}
    ~SocketGuard() { if (sock != INVALID_SOCKET) closesocket(sock); }
    
    SocketGuard(const SocketGuard&) = delete;
    SocketGuard& operator=(const SocketGuard&) = delete;

    SocketGuard& operator=(SOCKET s) {
        if (sock != INVALID_SOCKET) closesocket(sock);
        sock = s;
        return *this;
    }

    SOCKET get() const { return sock; }
    bool isValid() const { return sock != INVALID_SOCKET; }
private:
    SOCKET sock;
};
