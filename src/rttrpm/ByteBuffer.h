#pragma once

#include <vector>
#include <cstdint>
#include <string>

class ByteBuffer {
public:
    void writeUInt8(uint8_t val);
    void writeUInt16(uint16_t val);   // big-endian
    void writeUInt32(uint32_t val);   // big-endian
    void writeFloat(float val);       // big-endian IEEE 754
    void writeDouble(double val);     // big-endian IEEE 754
    void writeString(const std::string& str);
    void writeBytes(const uint8_t* data, size_t len);
    void writeBytes(const std::vector<uint8_t>& data);

    // Patch a previously written UInt16 at a specific byte offset
    void patchUInt16(size_t offset, uint16_t val);

    const std::vector<uint8_t>& data() const { return m_data; }
    size_t size() const { return m_data.size(); }
    void clear() { m_data.clear(); }

private:
    std::vector<uint8_t> m_data;
};
