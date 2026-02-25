#include "natnet/MocapFrame.h"

void FrameBuffer::store(const MocapFrame& frame) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_frame = frame;
    m_newData = true;
}

MocapFrame FrameBuffer::load() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_frame;
}

bool FrameBuffer::hasNewData() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_newData;
}

void FrameBuffer::markConsumed() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_newData = false;
}
