#pragma once

#include "Arena.h"
#include "SkipList.h"
#include "WAL.h"
#include "SSTable.h"

#include <string>
#include <memory>
#include <mutex>
#include <vector>

namespace kvstore {

class StorageEngine {
public:
    explicit StorageEngine(const std::string& db_path);
    ~StorageEngine();

    StorageEngine(const StorageEngine&) = delete;
    StorageEngine& operator=(const StorageEngine&) = delete;

    void Put(const std::string& key, const std::string& value);
    void Delete(const std::string& key);
    
    // Return true if key was found
    bool Get(const std::string& key, std::string& value);

private:
    void Recover();
    void FlushMemTable();

    std::string db_path_;
    std::mutex mutex_;
    
    std::unique_ptr<Arena> arena_;
    std::unique_ptr<SkipList> memtable_;
    std::unique_ptr<WAL> wal_;

    // In a real system, tables are merged, here we just append to level 0
    std::vector<std::unique_ptr<SSTableReader>> sstables_;
    int next_sstable_id_;

    const size_t kMaxMemTableSize = 4 * 1024 * 1024; // 4 MB flush threshold
};

} // namespace kvstore
