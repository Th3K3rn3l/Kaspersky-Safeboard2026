#include <iostream>
#include <string>
#include <vector>
#include <queue>
#include <fstream>
#include <nlohmann/json.hpp>
#include <WinSock2.h>
#include "guard.h" 
#include "aho_corasick.h"

using json = nlohmann::json;

int main(int argc, char* argv[]) {
    if (argc < 3) {
        std::cerr << "[Worker] Not enough arguments!" << std::endl;
        return 1;
    }

    std::vector<std::string> sigs;
    std::ifstream file(argv[2]);
    if (file.is_open()) {
        try {
            json config = json::parse(file);
            sigs = config["signatures"].get<std::vector<std::string>>();
        } catch (...) { return 1; }
        file.close();
    }

    WsaGuard wsa;
    SOCKET s = static_cast<SOCKET>(std::stoull(argv[1]));
    SocketGuard clientSocket(s);

    AhoCorasick ac;
    for (int i = 0; i < sigs.size(); i++) {
        ac.add_pattern(sigs[i], i);
    }
    ac.build();

    std::vector<int> stats(sigs.size(), 0);
    Node* curr = ac.get_root();
    
    char buffer[4096];
    int bytesReceived;
    int totalFound = 0;

    while ((bytesReceived = recv(clientSocket.get(), buffer, sizeof(buffer), 0)) > 0) {
        for (int i = 0; i < bytesReceived; i++) {
            unsigned char c = static_cast<unsigned char>(buffer[i]);
            
            curr = curr->next[c];

            if (!curr->pattern_indices.empty()) {
                for (int id : curr->pattern_indices) {
                    stats[id]++;
                    totalFound++;
                }
            }
        }
    }

    std::string verdict;
    if (totalFound > 0) {
        verdict = "FOUND " + std::to_string(totalFound) + " THREATS\n";
    } else {
        verdict = "FILE CLEAN\n";
    }
    
    send(clientSocket.get(), verdict.c_str(), (int)verdict.length(), 0);
    
    std::cout << "[Worker] Scan complete. Total: " << totalFound << std::endl;
    json report;
    report["file_checked"] = 1;
    report["patterns"] = {};
    for(int i = 0; i < sigs.size(); ++i) {
        if(stats[i] > 0) {
            report["patterns"][sigs[i]] = stats[i];
        }
    }

    HANDLE hPipe = CreateFileA("\\\\.\\pipe\\ScannerStats_Internal", GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (hPipe != INVALID_HANDLE_VALUE) {
        std::string data = report.dump();
        DWORD written;
        WriteFile(hPipe, data.c_str(), (DWORD)data.length(), &written, NULL);
        CloseHandle(hPipe);
    }
    return 0;
}