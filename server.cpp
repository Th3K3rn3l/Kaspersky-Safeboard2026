#include <iostream>
#include <WinSock2.h>
#include <WS2tcpip.h>
#include <vector>
#include <string>
#include "guard.h"
#include <thread>
#include <mutex>
#include <map>
#include <atomic>
#include <csignal>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

struct GlobalStats {
    int totalFilesChecked = 0;
    std::map<std::string, int> patternCounts;
    std::mutex mtx;
} g_stats;

std::atomic<bool> g_running{ true };
SOCKET g_listenSocket = INVALID_SOCKET;
std::vector<HANDLE> g_workerProcesses;
std::mutex g_processMtx;

void signalHandler(int) {
    g_running = false;
    if (g_listenSocket != INVALID_SOCKET) {
        closesocket(g_listenSocket);
    }
}

void internalStatsThread() {
    while (g_running) {
        HANDLE hPipe = CreateNamedPipeA(
            "\\\\.\\pipe\\ScannerStats_Internal",
            PIPE_ACCESS_INBOUND,
            PIPE_TYPE_BYTE | PIPE_WAIT,
            PIPE_UNLIMITED_INSTANCES,
            0, 0, 0, NULL
        );

        if (hPipe == INVALID_HANDLE_VALUE) continue;

        BOOL connected = ConnectNamedPipe(hPipe, NULL);
        if (!connected && GetLastError() != ERROR_PIPE_CONNECTED) {
            CloseHandle(hPipe);
            continue;
        }

        if (!g_running) {
            DisconnectNamedPipe(hPipe);
            CloseHandle(hPipe);
            break;
        }

        char buffer[4096];
        DWORD bytesRead;

        if (ReadFile(hPipe, buffer, sizeof(buffer) - 1, &bytesRead, NULL)) {
            buffer[bytesRead] = '\0';
            try {
                auto report = json::parse(buffer);
                std::lock_guard<std::mutex> lock(g_stats.mtx);
                g_stats.totalFilesChecked += report["file_checked"].get<int>();
                for (auto& [pattern, count] : report["patterns"].items()) {
                    g_stats.patternCounts[pattern] += count.get<int>();
                }
            } catch (...) {}
        }

        DisconnectNamedPipe(hPipe);
        CloseHandle(hPipe);
    }
}

void externalStatsThread() {
    while (g_running) {
        HANDLE hPipe = CreateNamedPipeA(
            "\\\\.\\pipe\\ScannerStats_External",
            PIPE_ACCESS_OUTBOUND,
            PIPE_TYPE_BYTE | PIPE_WAIT,
            PIPE_UNLIMITED_INSTANCES,
            0, 0, 0, NULL
        );

        if (hPipe == INVALID_HANDLE_VALUE) continue;

        BOOL connected = ConnectNamedPipe(hPipe, NULL);
        if (!connected && GetLastError() != ERROR_PIPE_CONNECTED) {
            CloseHandle(hPipe);
            continue;
        }

        if (!g_running) {
            DisconnectNamedPipe(hPipe);
            CloseHandle(hPipe);
            break;
        }

        json response;
        {
            std::lock_guard<std::mutex> lock(g_stats.mtx);
            response["total_files"] = g_stats.totalFilesChecked;
            response["all_patterns"] = g_stats.patternCounts;
        }

        std::string data = response.dump();
        DWORD written;
        WriteFile(hPipe, data.c_str(), (DWORD)data.length(), &written, NULL);

        DisconnectNamedPipe(hPipe);
        CloseHandle(hPipe);
    }
}

void wakeupThreads() {
    g_running = false;

    struct PipeWake {
        const char* name;
        DWORD access;
    };

    PipeWake pipes[] = {
        { "\\\\.\\pipe\\ScannerStats_Internal", GENERIC_WRITE },
        { "\\\\.\\pipe\\ScannerStats_External", GENERIC_READ }
    };

    for (const auto& p : pipes) {
        for (int i = 0; i < 5; ++i) {
            HANDLE hPipe = CreateFileA(
                p.name,
                p.access,
                0,
                NULL,
                OPEN_EXISTING,
                0,
                NULL
            );

            if (hPipe != INVALID_HANDLE_VALUE) {
                CloseHandle(hPipe);
                break;
            }
            Sleep(10);
        }
    }
}

int main(int argc, char* argv[]) {
    if (argc < 3) return 1;

    signal(SIGINT, signalHandler);

    WsaGuard wsaguard;
    if (!wsaguard.isSuccess()) return 1;

    std::thread t1(internalStatsThread);
    std::thread t2(externalStatsThread);

    SOCKADDR_IN addr;
    inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);
    addr.sin_port = htons(std::stoi(argv[2]));
    addr.sin_family = AF_INET;

    SocketGuard Lsocket = socket(AF_INET, SOCK_STREAM, NULL);
    g_listenSocket = Lsocket.get();

    if (bind(g_listenSocket, (SOCKADDR*)&addr, sizeof(addr)) != 0) return 1;
    if (listen(g_listenSocket, SOMAXCONN) != 0) return 1;

    std::cout << "Server started" << std::endl;

    while (g_running) {
        int addrSize = sizeof(addr);
        SOCKET clientSock = accept(g_listenSocket, (SOCKADDR*)&addr, &addrSize);

        if (clientSock == INVALID_SOCKET) {
            if (!g_running) break;
            continue;
        }

        SetHandleInformation((HANDLE)clientSock, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);

        std::string cmdLine = "ScannerWorker.exe " + std::to_string(clientSock) + " " + argv[1];

        STARTUPINFOA si = { sizeof(si) };
        PROCESS_INFORMATION pi = { 0 };

        if (CreateProcessA(NULL, &cmdLine[0], NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi)) {
            std::lock_guard<std::mutex> lock(g_processMtx);
            g_workerProcesses.push_back(pi.hProcess);
            CloseHandle(pi.hThread);
        } else {
            closesocket(clientSock);
        }
    }

    std::cout << "Shutting down" << std::endl;

    {
        std::lock_guard<std::mutex> lock(g_processMtx);
        for (HANDLE hProc : g_workerProcesses) {
            WaitForSingleObject(hProc, INFINITE);
            CloseHandle(hProc);
        }
    }

    wakeupThreads();

    if (t1.joinable()) t1.join();
    if (t2.joinable()) t2.join();

    return 0;
}