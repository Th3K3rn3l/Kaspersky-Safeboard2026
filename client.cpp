#include <iostream>
#include <WinSock2.h>
#include <WS2tcpip.h>
#include <Windows.h>
#include <fstream>
#include "guard.h"
#include <string>



int main(int argc, char* argv[]) {
    if (argc < 3) {
        std::cerr << "Usage: " << argv[0] << " <file_path> <port>" << std::endl;
        return 1;
    }

  
    WsaGuard wsa;
    if (!wsa.isSuccess()) {
        std::cerr << "WSAStartup failed: " << wsa.getError() << std::endl;
        return 1;
    }
  
    SOCKADDR_IN addr;
    inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);
    addr.sin_port = htons(std::stoi(argv[2]));
    addr.sin_family = AF_INET;
  
    SocketGuard Csocket = socket(AF_INET, SOCK_STREAM, NULL);
    if (Csocket.get() == INVALID_SOCKET)
    {
        std::cerr << "Failed to create socket" << std::endl;
        return 1;
    }
    int conRes = connect(Csocket.get(), (SOCKADDR*)&addr, sizeof(addr));
    if (conRes != 0)
    {
        std::cerr << "Connection Failed" << std::endl;
        return 1;
    }
    std::cout << "Connection established" << std::endl;
  
    std::ifstream file(argv[1], std::ios::binary); 
    if (!file.is_open()) {
        std::cerr << "Could not open file: " << argv[1] << std::endl;
        return 1;
    }

    const size_t CHUNK_SIZE = 4096;
    char fileBuffer[CHUNK_SIZE];
    long long totalSent = 0;

  
    while (file.read(fileBuffer, CHUNK_SIZE) || file.gcount() > 0) {
        std::streamsize bytesRead = file.gcount();
        int sentNow = 0;
        while (sentNow < bytesRead) {
            int res = send(Csocket.get(), fileBuffer + sentNow, (int)bytesRead - sentNow, 0);
            if (res == SOCKET_ERROR) {
                std::cerr << "Send failed: " << WSAGetLastError() << std::endl;
                return 1;
            }
            sentNow += res;
        }
        totalSent += sentNow;
    }
    std::cout << "Sent " << totalSent << " bytes total." << std::endl;

  
    if (shutdown(Csocket.get(), SD_SEND) == SOCKET_ERROR) {
        std::cerr << "Shutdown failed: " << WSAGetLastError() << std::endl;
        return 1;
    }

  
    char recvBuffer[1024];
    int bytesReceived = recv(Csocket.get(), recvBuffer, sizeof(recvBuffer) - 1, 0);
    if (bytesReceived > 0) {
        recvBuffer[bytesReceived] = '\0';
        std::cout << "Server verdict: " << recvBuffer << std::endl;
    }
    return 0;
}