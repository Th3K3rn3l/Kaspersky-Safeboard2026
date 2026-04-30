#include <gtest/gtest.h>
#include "aho_corasick.h"
#include <vector>
#include <string>
#include <thread>
#include <sstream>
#include <nlohmann/json.hpp>

static std::vector<int> mock_scan(const std::vector<std::string>& patterns, const std::string& text) {
    AhoCorasick ac;
    for (size_t i = 0; i < patterns.size(); ++i) {
        ac.add_pattern(patterns[i], static_cast<int>(i));
    }
    ac.build();

    Node* curr = ac.get_root();
    std::vector<int> stats(patterns.size(), 0);

    for (unsigned char c : text) {
        curr = curr->next[c];
        for (int id : curr->pattern_indices) {
            stats[id]++;
        }
    }
    return stats;
}

TEST(AhoCorasickTest, SimpleMatch) {
    AhoCorasick ac;
    ac.add_pattern("he", 0);
    ac.add_pattern("she", 1);
    ac.build();

    Node* curr = ac.get_root();
    std::string text = "she";

    int found = 0;
    for (char c : text) {
        curr = curr->next[static_cast<unsigned char>(c)];
        found += static_cast<int>(curr->pattern_indices.size());
    }

    EXPECT_EQ(found, 2);
}

TEST(AhoCorasickTest, MultiplePatterns) {
    AhoCorasick ac;
    ac.add_pattern("a", 0);
    ac.add_pattern("ab", 1);
    ac.add_pattern("abc", 2);
    ac.build();

    Node* curr = ac.get_root();
    std::string text = "abc";

    int found = 0;
    for (char c : text) {
        curr = curr->next[static_cast<unsigned char>(c)];
        found += static_cast<int>(curr->pattern_indices.size());
    }

    EXPECT_EQ(found, 3);
}

TEST(AhoCorasickTest, OverlappingPatterns) {
    AhoCorasick ac;
    ac.add_pattern("he", 0);
    ac.add_pattern("she", 1);
    ac.add_pattern("hers", 2);
    ac.build();

    Node* curr = ac.get_root();
    std::string text = "hers";

    int found = 0;
    for (char c : text) {
        curr = curr->next[static_cast<unsigned char>(c)];
        found += static_cast<int>(curr->pattern_indices.size());
    }

    EXPECT_EQ(found, 2);
}

TEST(AhoCorasickTest, EmptyText) {
    AhoCorasick ac;
    ac.add_pattern("test", 0);
    ac.build();

    Node* curr = ac.get_root();
    std::string text = "";

    int found = 0;
    for (char c : text) {
        curr = curr->next[static_cast<unsigned char>(c)];
        found += static_cast<int>(curr->pattern_indices.size());
    }

    EXPECT_EQ(found, 0);
}

TEST(AhoCorasickTest, NoMatches) {
    AhoCorasick ac;
    ac.add_pattern("virus", 0);
    ac.add_pattern("trojan", 1);
    ac.build();

    Node* curr = ac.get_root();
    std::string text = "clean safe text";

    int found = 0;
    for (char c : text) {
        curr = curr->next[static_cast<unsigned char>(c)];
        found += static_cast<int>(curr->pattern_indices.size());
    }

    EXPECT_EQ(found, 0);
}

TEST(AhoCorasickTest, PrefixChainPatterns) {
    std::vector<std::string> patterns = { "a", "aa", "aaa" };
    std::string text = "aaaaa";
    auto stats = mock_scan(patterns, text);

    EXPECT_EQ(stats[0], 5);
    EXPECT_EQ(stats[1], 4);
    EXPECT_EQ(stats[2], 3);
}

TEST(AhoCorasickTest, RepeatedPatternInConfig) {
    std::vector<std::string> patterns = { "virus", "virus" };
    std::string text = "virus clean virus";
    auto stats = mock_scan(patterns, text);

    EXPECT_EQ(stats[0], 2);
    EXPECT_EQ(stats[1], 2);
}

TEST(AhoCorasickTest, MultipleOverlapsInText) {
    std::vector<std::string> patterns = { "ab", "ba" };
    std::string text = "ababa";
    auto stats = mock_scan(patterns, text);

    EXPECT_EQ(stats[0], 2);
    EXPECT_EQ(stats[1], 2);
}

TEST(WorkerLogicTest, SinglePattern) {
    std::vector<std::string> patterns = { "virus" };
    std::string text = "this file contains virus and virus again";
    auto stats = mock_scan(patterns, text);

    EXPECT_EQ(stats[0], 2);
}

TEST(WorkerLogicTest, MultiplePatterns) {
    std::vector<std::string> patterns = { "malware", "trojan", "virus" };
    std::string text = "virus trojan malware malware virus trojan";
    auto stats = mock_scan(patterns, text);

    EXPECT_EQ(stats[0], 2);
    EXPECT_EQ(stats[1], 2);
    EXPECT_EQ(stats[2], 2);
}

TEST(WorkerLogicTest, OverlappingPatterns) {
    std::vector<std::string> patterns = { "abc", "bcd", "cd" };
    std::string text = "abcdcd";
    auto stats = mock_scan(patterns, text);

    EXPECT_EQ(stats[0], 1); 
    EXPECT_EQ(stats[1], 1); 
    EXPECT_EQ(stats[2], 2); 
}
TEST(WorkerLogicTest, NoThreatsFound) {
    std::vector<std::string> patterns = { "virus", "trojan" };
    std::string text = "this file is clean and safe";
    auto stats = mock_scan(patterns, text);

    EXPECT_EQ(stats[0], 0);
    EXPECT_EQ(stats[1], 0);
}

TEST(ClientServerTest, MockSendReceive) {
    std::stringstream ss;

    auto client_send = [&ss]() {
        std::string fileContent = "this is a test file with virus inside";
        ss << fileContent;
    };

    auto server_receive = [&ss]() -> std::string {
        std::string buffer;
        std::getline(ss, buffer);
        return buffer;
    };

    std::thread t1(client_send);
    t1.join();

    std::string received = server_receive();
    size_t pos = received.find("virus");
    EXPECT_NE(pos, std::string::npos);
}

TEST(ClientServerTest, EmptyTransmission) {
    std::stringstream ss;

    auto client_send = [&ss]() {
        std::string fileContent = "";
        ss << fileContent;
    };

    auto server_receive = [&ss]() -> std::string {
        std::string buffer;
        std::getline(ss, buffer);
        return buffer;
    };

    std::thread t1(client_send);
    t1.join();

    std::string received = server_receive();
    EXPECT_TRUE(received.empty());
}

TEST(StatsJsonTest, BuildReport) {
    nlohmann::json report;
    report["file_checked"] = 1;
    report["patterns"] = { {"virus", 2}, {"trojan", 1} };

    std::string jsonStr = report.dump();
    auto parsed = nlohmann::json::parse(jsonStr);

    EXPECT_EQ(parsed["file_checked"], 1);
    EXPECT_EQ(parsed["patterns"]["virus"], 2);
    EXPECT_EQ(parsed["patterns"]["trojan"], 1);
}

TEST(StatsJsonTest, EmptyReport) {
    nlohmann::json report;
    report["file_checked"] = 0;
    report["patterns"] = {};

    std::string jsonStr = report.dump();
    auto parsed = nlohmann::json::parse(jsonStr);

    EXPECT_EQ(parsed["file_checked"], 0);
    EXPECT_TRUE(parsed["patterns"].empty());
}

TEST(StatsJsonTest, ManyPatternsReport) {
    nlohmann::json report;
    report["file_checked"] = 3;
    report["patterns"] = {
        {"virus", 5},
        {"trojan", 2},
        {"worm", 7}
    };

    std::string jsonStr = report.dump();
    auto parsed = nlohmann::json::parse(jsonStr);

    EXPECT_EQ(parsed["file_checked"], 3);
    EXPECT_EQ(parsed["patterns"]["virus"], 5);
    EXPECT_EQ(parsed["patterns"]["trojan"], 2);
    EXPECT_EQ(parsed["patterns"]["worm"], 7);
}