cmake_minimum_required(VERSION 3.15)
project(KasperskyTest)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(WIN32)
    set(LIBS ws2_32) 
endif()

include(FetchContent)
FetchContent_Declare(
  json
  URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
)
FetchContent_MakeAvailable(json)

add_library(Core
    aho_corasick.cpp
)

add_executable(ScannerClient client.cpp)
target_link_libraries(ScannerClient PRIVATE ${LIBS})

add_executable(ScannerServer server.cpp)
target_link_libraries(ScannerServer PRIVATE ${LIBS})

add_executable(ScannerWorker worker.cpp)
target_link_libraries(ScannerWorker PRIVATE 
    ${LIBS} 
    nlohmann_json::nlohmann_json
)
target_link_libraries(ScannerWorker PRIVATE Core ${LIBS})


add_executable(StatsUtility utils.cpp)
target_link_libraries(StatsUtility PRIVATE ${LIBS})

FetchContent_Declare(
  googletest
  URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip
)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)
enable_testing()
add_executable(UnitTests tests.cpp)

target_link_libraries(UnitTests
    PRIVATE
    Core
    GTest::gtest
    GTest::gtest_main
)

add_test(NAME UnitTests COMMAND UnitTests)