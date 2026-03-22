#include "../include/kvstore/WAL.h"
#include <stdexcept>
#include <iostream>

namespace kvstore {

// Basic CRC32 implementation for verifying log record integrity
uint32_t WAL::CalculateCRC32(const char* data, size_t length) {
    uint32_t crc = 0xFFFFFFFF;
    for (size_t i = 0; i < length; i++) {
        crc ^= static_cast<uint8_t>(data[i]);
        for (int j = 0; j < 8; j++) {
            crc = (crc >> 1) ^ (0xEDB88320 & (-(crc & 1)));
        }
    }
    return ~crc;
}

WAL::WAL(const std::string& filepath) : filepath_(filepath) {
    file_.open(filepath, std::ios::app | std::ios::binary);
    if (!file_.is_open()) {
        throw std::runtime_error("Failed to open or create WAL file: " + filepath);
    }
}

WAL::~WAL() {
    if (file_.is_open()) {
        file_.close();
    }
}

void WAL::Append(Opcode opcode, const std::string& key, const std::string& value) {
    std::string record_data;
    record_data.push_back(static_cast<char>(opcode));
    
    uint32_t key_len = static_cast<uint32_t>(key.size());
    record_data.append(reinterpret_cast<const char*>(&key_len), sizeof(key_len));
    record_data.append(key);

    if (opcode == Opcode::Put) {
        uint32_t val_len = static_cast<uint32_t>(value.size());
        record_data.append(reinterpret_cast<const char*>(&val_len), sizeof(val_len));
        record_data.append(value);
    }

    uint32_t crc = CalculateCRC32(record_data.data(), record_data.size());

    file_.write(reinterpret_cast<const char*>(&crc), sizeof(crc));
    file_.write(record_data.data(), record_data.size());
}

void WAL::Sync() {
    file_.flush();
}

void WAL::Clear() {
    file_.close();
    file_.open(filepath_, std::ios::out | std::ios::trunc | std::ios::binary);
    file_.close();
    file_.open(filepath_, std::ios::app | std::ios::binary);
}

std::vector<LogRecord> WAL::Recover() {
    std::vector<LogRecord> records;
    std::ifstream in(filepath_, std::ios::binary);
    if (!in.is_open()) { return records; }

    while (in.peek() != EOF) {
        uint32_t stored_crc;
        if (!in.read(reinterpret_cast<char*>(&stored_crc), sizeof(stored_crc))) break;

        uint8_t opcode_raw;
        if (!in.read(reinterpret_cast<char*>(&opcode_raw), sizeof(opcode_raw))) break;

        Opcode opcode = static_cast<Opcode>(opcode_raw);

        uint32_t key_len;
        if (!in.read(reinterpret_cast<char*>(&key_len), sizeof(key_len))) break;

        std::string key(key_len, '\0');
        if (!in.read(&key[0], key_len)) break;

        std::string value;
        if (opcode == Opcode::Put) {
            uint32_t val_len;
            if (!in.read(reinterpret_cast<char*>(&val_len), sizeof(val_len))) break;
            value.resize(val_len);
            if (!in.read(&value[0], val_len)) break;
        }

        std::string record_data;
        record_data.push_back(opcode_raw);
        record_data.append(reinterpret_cast<const char*>(&key_len), sizeof(key_len));
        record_data.append(key);
        if (opcode == Opcode::Put) {
            uint32_t val_len = static_cast<uint32_t>(value.size());
            record_data.append(reinterpret_cast<const char*>(&val_len), sizeof(val_len));
            record_data.append(value);
        }

        uint32_t calculated_crc = CalculateCRC32(record_data.data(), record_data.size());
        if (calculated_crc != stored_crc) {
            std::cerr << "WAL Recovery: CRC mismatch. Reached a partial or corrupted end of log.\n";
            break; 
        }

        records.push_back({opcode, std::move(key), std::move(value)});
    }

    return records;
}

} // namespace kvstore
