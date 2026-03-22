#pragma once

#include <string>
#include <vector>
#include <fstream>
#include <cstdint>

namespace kvstore {

class SSTableBuilder {
public:
    explicit SSTableBuilder(const std::string& filepath);
    ~SSTableBuilder();
    
    // Add key and value to file. MUST be called in strictly increasing order of keys
    void Add(const std::string& key, const std::string& value);
    void Finish();

private:
    std::string filepath_;
    std::ofstream file_;
    uint64_t current_offset_;

    struct IndexEntry {
        std::string key;
        uint64_t offset;
    };
    std::vector<IndexEntry> index_;
};

class SSTableReader {
public:
    explicit SSTableReader(const std::string& filepath);
    ~SSTableReader();
    
    // Finds the key using an in-memory sparse (or dense here) index, then disk lookup
    bool Get(const std::string& key, std::string& value);

private:
    void LoadIndex();

    std::string filepath_;
    std::ifstream file_;
    
    struct IndexEntry {
        std::string key;
        uint64_t offset;
    };
    std::vector<IndexEntry> index_;
};

} // namespace kvstore
