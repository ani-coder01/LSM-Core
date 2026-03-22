#include "../include/kvstore/SSTable.h"
#include <stdexcept>
#include <algorithm>

namespace kvstore {

// --- SSTableBuilder ---

SSTableBuilder::SSTableBuilder(const std::string& filepath)
    : filepath_(filepath), current_offset_(0) {
    file_.open(filepath, std::ios::out | std::ios::binary | std::ios::trunc);
    if (!file_.is_open()) {
        throw std::runtime_error("Failed to create SSTable file: " + filepath);
    }
}

SSTableBuilder::~SSTableBuilder() {
    if (file_.is_open()) {
        file_.close();
    }
}

void SSTableBuilder::Add(const std::string& key, const std::string& value) {
    // Append index metadata
    index_.push_back({key, current_offset_});

    uint32_t key_len = static_cast<uint32_t>(key.size());
    file_.write(reinterpret_cast<const char*>(&key_len), sizeof(key_len));
    file_.write(key.data(), key.size());

    uint32_t val_len = static_cast<uint32_t>(value.size());
    file_.write(reinterpret_cast<const char*>(&val_len), sizeof(val_len));
    file_.write(value.data(), value.size());
    
    current_offset_ += sizeof(key_len) + key.size() + sizeof(val_len) + value.size();
}

void SSTableBuilder::Finish() {
    uint64_t index_offset = current_offset_;

    // Write internal index sequentially
    for (const auto& entry : index_) {
        uint32_t key_len = static_cast<uint32_t>(entry.key.size());
        file_.write(reinterpret_cast<const char*>(&key_len), sizeof(key_len));
        file_.write(entry.key.data(), entry.key.size());
        file_.write(reinterpret_cast<const char*>(&entry.offset), sizeof(entry.offset));
    }

    // Write 8-byte footer containing just the start offset of the index block
    file_.write(reinterpret_cast<const char*>(&index_offset), sizeof(index_offset));
    file_.close();
}

// --- SSTableReader ---

SSTableReader::SSTableReader(const std::string& filepath) : filepath_(filepath) {
    file_.open(filepath, std::ios::in | std::ios::binary);
    if (!file_.is_open()) {
        throw std::runtime_error("Failed to open SSTable file: " + filepath);
    }
    LoadIndex();
}

SSTableReader::~SSTableReader() {
    if (file_.is_open()) file_.close();
}

void SSTableReader::LoadIndex() {
    file_.seekg(-8, std::ios::end);
    if (!file_.good()) return; // File is either empty, broken or invalid size
    
    uint64_t index_offset;
    file_.read(reinterpret_cast<char*>(&index_offset), sizeof(index_offset));
    
    std::streampos end_pos = file_.tellg(); 
    file_.seekg(static_cast<std::streamoff>(index_offset), std::ios::beg);

    while (file_.tellg() < end_pos && file_.good()) {
        uint32_t key_len;
        if (!file_.read(reinterpret_cast<char*>(&key_len), sizeof(key_len))) break;

        std::string key(key_len, '\0');
        file_.read(&key[0], key_len);

        uint64_t offset;
        file_.read(reinterpret_cast<char*>(&offset), sizeof(offset));
        
        index_.push_back({std::move(key), offset});
    }
}

bool SSTableReader::Get(const std::string& key, std::string& value) {
    auto it = std::lower_bound(index_.begin(), index_.end(), key, 
        [](const IndexEntry& entry, const std::string& search_key) {
            return entry.key < search_key;
        });

    if (it == index_.end() || it->key != key) {
        return false;
    }

    uint64_t record_offset = it->offset;
    file_.seekg(static_cast<std::streamoff>(record_offset), std::ios::beg);
    
    uint32_t key_len;
    file_.read(reinterpret_cast<char*>(&key_len), sizeof(key_len));
    file_.seekg(key_len, std::ios::cur); 
    
    uint32_t val_len;
    file_.read(reinterpret_cast<char*>(&val_len), sizeof(val_len));
    
    value.resize(val_len);
    file_.read(&value[0], val_len);
    
    return true;
}

} // namespace kvstore
