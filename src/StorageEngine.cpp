#include "../include/kvstore/StorageEngine.h"
#include <filesystem>
#include <iostream>

namespace kvstore {

StorageEngine::StorageEngine(const std::string& db_path) 
    : db_path_(db_path), next_sstable_id_(0) {
    
    std::filesystem::create_directories(db_path_);

    arena_ = std::make_unique<Arena>();
    memtable_ = std::make_unique<SkipList>(arena_.get());
    
    std::string wal_path = db_path_ + "/wal.log";
    wal_ = std::make_unique<WAL>(wal_path);

    // Naively load existing SSTables on startup.
    // They are loaded in lexicographical order (table_0.sst, table_1.sst, etc)
    std::vector<std::string> table_files;
    for (const auto& entry : std::filesystem::directory_iterator(db_path_)) {
        if (entry.path().string().find(".sst") != std::string::npos) {
            table_files.push_back(entry.path().string());
        }
    }
    std::sort(table_files.begin(), table_files.end());

    for (const auto& table_path : table_files) {
        sstables_.push_back(std::make_unique<SSTableReader>(table_path));
        next_sstable_id_++;
    }

    Recover();
}

StorageEngine::~StorageEngine() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (arena_->MemoryUsage() > 0) {
        FlushMemTable();
    }
}

void StorageEngine::Recover() {
    auto records = wal_->Recover();
    for (const auto& record : records) {
        if (record.opcode == Opcode::Put) {
            memtable_->Insert(record.key, record.value);
        } else if (record.opcode == Opcode::Delete) {
            // Use empty string as tombstone
            memtable_->Insert(record.key, ""); 
        }
    }
}

void StorageEngine::Put(const std::string& key, const std::string& value) {
    std::lock_guard<std::mutex> lock(mutex_);
    wal_->Append(Opcode::Put, key, value);
    memtable_->Insert(key, value);

    if (arena_->MemoryUsage() >= kMaxMemTableSize) {
        FlushMemTable();
    }
}

void StorageEngine::Delete(const std::string& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    wal_->Append(Opcode::Delete, key, "");
    memtable_->Insert(key, "");

    if (arena_->MemoryUsage() >= kMaxMemTableSize) {
        FlushMemTable();
    }
}

bool StorageEngine::Get(const std::string& key, std::string& value) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    // Check MemTable first
    if (memtable_->Get(key, value)) {
        if (value.empty()) return false; 
        return true;
    }

    // Check SSTables from newest to oldest
    for (auto it = sstables_.rbegin(); it != sstables_.rend(); ++it) {
        if ((*it)->Get(key, value)) {
            if (value.empty()) return false; // Tombstone found in a newer table
            return true;
        }
    }

    return false;
}

void StorageEngine::FlushMemTable() {
    if (arena_->MemoryUsage() <= sizeof(Arena)) return;

    std::string sst_path = db_path_ + "/table_" + std::to_string(next_sstable_id_++) + ".sst";
    SSTableBuilder builder(sst_path);

    SkipList::Iterator it(memtable_.get());
    for (it.SeekToFirst(); it.Valid(); it.Next()) {
        builder.Add(it.Key(), it.Value());
    }
    builder.Finish();

    wal_->Clear();
    
    // Rotate MemTable
    arena_ = std::make_unique<Arena>();
    memtable_ = std::make_unique<SkipList>(arena_.get());

    sstables_.push_back(std::make_unique<SSTableReader>(sst_path));
}

} // namespace kvstore
