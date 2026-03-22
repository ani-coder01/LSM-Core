#pragma once
#include <string>
#include <fstream>
#include <cstdint>
#include <vector>

namespace kvstore {

enum class Opcode : uint8_t {
    Put = 0x01,
    Delete = 0x02
};

struct LogRecord {
    Opcode opcode;
    std::string key;
    std::string value;
};

// Write-Ahead Log implementation. Each record layout on disk:
// [CRC32: 4 bytes][Opcode: 1 byte][KeyLen: 4 bytes][Key...][ValLen if PUT: 4 bytes][Val...]
class WAL {
public:
    explicit WAL(const std::string& filepath);
    ~WAL();

    WAL(const WAL&) = delete;
    WAL& operator=(const WAL&) = delete;

    void Append(Opcode opcode, const std::string& key, const std::string& value = "");
    void Sync();
    void Clear();
    
    // Reads all completely written records to replay states after a crash
    std::vector<LogRecord> Recover();

private:
    uint32_t CalculateCRC32(const char* data, size_t length);
    
    std::string filepath_;
    std::ofstream file_;
};

} // namespace kvstore
