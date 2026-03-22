#pragma once

#include <string>
#include <vector>
#include <cstdint>

namespace kvstore {

enum class RequestOpcode : uint8_t {
    Get = 0x01,
    Put = 0x02,
    Delete = 0x03
};

enum class ResponseStatus : uint8_t {
    Ok = 0x00,
    NotFound = 0x01,
    Error = 0x02
};

struct RequestFrame {
    RequestOpcode opcode;
    std::string key;
    std::string value; // Only for PUT
};

struct ResponseFrame {
    ResponseStatus status;
    std::string value; // Only for GET OK
};

class Protocol {
public:
    // Serializes a Response to raw bytes (with prefix length header)
    static std::vector<uint8_t> SerializeResponse(const ResponseFrame& res) {
        std::vector<uint8_t> buf;
        uint32_t msg_size = 1 + static_cast<uint32_t>(res.value.size()); // Status (1) + Value Lens
        
        // Append MsgSize (4 bytes)
        buf.insert(buf.end(), reinterpret_cast<const uint8_t*>(&msg_size), reinterpret_cast<const uint8_t*>(&msg_size) + 4);
        
        // Append Status
        buf.push_back(static_cast<uint8_t>(res.status));

        // Append Value without length (derived from MsgSize - 1)
        if (!res.value.empty()) {
            buf.insert(buf.end(), res.value.begin(), res.value.end());
        }

        return buf;
    }

    // Parses a Request from the raw payload (MsgSize prefix already stripped by reader loop)
    static bool ParseRequest(const std::vector<uint8_t>& payload, RequestFrame& req) {
        if (payload.empty()) return false;

        req.opcode = static_cast<RequestOpcode>(payload[0]);

        if (req.opcode == RequestOpcode::Get || req.opcode == RequestOpcode::Delete) {
            // Layout: [Opcode (1)][KeyLen (4)][Key]
            if (payload.size() < 5) return false;
            uint32_t key_len = *reinterpret_cast<const uint32_t*>(&payload[1]);
            if (payload.size() < 5 + key_len) return false;
            req.key = std::string(reinterpret_cast<const char*>(&payload[5]), key_len);
            return true;
        } 
        else if (req.opcode == RequestOpcode::Put) {
            // Layout: [Opcode (1)][KeyLen (4)][Key][ValLen(4)][Value]
            if (payload.size() < 5) return false;
            uint32_t key_len = *reinterpret_cast<const uint32_t*>(&payload[1]);
            if (payload.size() < 5 + key_len + 4) return false;
            
            req.key = std::string(reinterpret_cast<const char*>(&payload[5]), key_len);
            
            uint32_t val_pos = 5 + key_len;
            uint32_t val_len = *reinterpret_cast<const uint32_t*>(&payload[val_pos]);
            if (payload.size() < val_pos + 4 + val_len) return false;

            req.value = std::string(reinterpret_cast<const char*>(&payload[val_pos + 4]), val_len);
            return true;
        }

        return false;
    }
    
    // Create a Request (useful for the client)
    static std::vector<uint8_t> SerializeRequest(const RequestFrame& req) {
        std::vector<uint8_t> payload;
        payload.push_back(static_cast<uint8_t>(req.opcode));
        
        uint32_t key_len = static_cast<uint32_t>(req.key.size());
        payload.insert(payload.end(), reinterpret_cast<const uint8_t*>(&key_len), reinterpret_cast<const uint8_t*>(&key_len) + 4);
        payload.insert(payload.end(), req.key.begin(), req.key.end());

        if (req.opcode == RequestOpcode::Put) {
            uint32_t val_len = static_cast<uint32_t>(req.value.size());
            payload.insert(payload.end(), reinterpret_cast<const uint8_t*>(&val_len), reinterpret_cast<const uint8_t*>(&val_len) + 4);
            payload.insert(payload.end(), req.value.begin(), req.value.end());
        }

        std::vector<uint8_t> final_buf;
        uint32_t msg_size = static_cast<uint32_t>(payload.size()); // Prefix length
        final_buf.insert(final_buf.end(), reinterpret_cast<const uint8_t*>(&msg_size), reinterpret_cast<const uint8_t*>(&msg_size) + 4);
        final_buf.insert(final_buf.end(), payload.begin(), payload.end());
        return final_buf;
    }
};

} // namespace kvstore
