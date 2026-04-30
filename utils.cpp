#include <iostream>
#include <Windows.h>
#include <string>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

int main() {
    HANDLE hPipe;
    while (true) {
        hPipe = CreateFileA("\\\\.\\pipe\\ScannerStats_External",
            GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL);
        
        if (hPipe != INVALID_HANDLE_VALUE) break;
        if (GetLastError() != ERROR_PIPE_BUSY) {
            std::cerr << "Could not open pipe. Server might be down." << std::endl;
            return 1;
        }
        WaitNamedPipeA("\\\\.\\pipe\\ScannerStats_External", 2000);
    }

    char buffer[4096];
    DWORD bytesRead;
    if (ReadFile(hPipe, buffer, sizeof(buffer) - 1, &bytesRead, NULL)) {
        buffer[bytesRead] = '\0';
        try {
            auto stats = json::parse(buffer);
            std::cout << "=== Scan Statistics ===\n";
            std::cout << "Total files checked: " << stats["total_files"] << "\n";
            std::cout << "Patterns found:\n"; 
            for (auto& [pattern, count] : stats["all_patterns"].items()) {
                std::cout << "  - " << pattern << ": " << count << "\n";
            }
        } catch(std::exception& e) {
            std::cerr << "JSON parse error: " << e.what() << "\n";
        }
    }
    CloseHandle(hPipe);
    return 0;
}