#include "rttrpm/ByteBuffer.h"
#include <cstring>

void ByteBuffer::writeUInt8(uint8_t val) {
    m_data.push_back(val);
}

void ByteBuffer::writeUInt16(uint16_t val) {
    m_data.push_back(static_cast<uint8_t>((val >> 8) & 0xFF));
    m_data.push_back(static_cast<uint8_t>(val & 0xFF));
}

void ByteBuffer::writeUInt32(uint32_t val) {
    m_data.push_back(static_cast<uint8_t>((val >> 24) & 0xFF));
    m_data.push_back(static_cast<uint8_t>((val >> 16) & 0xFF));
    m_data.push_back(static_cast<uint8_t>((val >> 8) & 0xFF));
    m_data.push_back(static_cast<uint8_t>(val & 0xFF));
}

void ByteBuffer::writeFloat(float val) {
    // Native byte order (little-endian on x86) — matches BlackTrax wire format
    uint8_t bytes[4];
    std::memcpy(bytes, &val, 4);
    m_data.insert(m_data.end(), bytes, bytes + 4);
}

void ByteBuffer::writeDouble(double val) {
    // Native byte order (little-endian on x86) — matches BlackTrax wire format
    uint8_t bytes[8];
    std::memcpy(bytes, &val, 8);
    m_data.insert(m_data.end(), bytes, bytes + 8);
}

void ByteBuffer::writeString(const std::string& str) {
    m_data.insert(m_data.end(), str.begin(), str.end());
}

void ByteBuffer::writeBytes(const uint8_t* data, size_t len) {
    m_data.insert(m_data.end(), data, data + len);
}

void ByteBuffer::writeBytes(const std::vector<uint8_t>& data) {
    m_data.insert(m_data.end(), data.begin(), data.end());
}

void ByteBuffer::patchUInt16(size_t offset, uint16_t val) {
    if (offset + 1 < m_data.size()) {
        m_data[offset]     = static_cast<uint8_t>((val >> 8) & 0xFF);
        m_data[offset + 1] = static_cast<uint8_t>(val & 0xFF);
    }
}
